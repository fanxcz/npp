#include "driver/driver_internal.hpp"

#ifdef NPP_BUILD_EASYASM_ADAPTER
#include "easyasm_adapter.hpp"
#include "easyasm_codegen.hpp"
#endif

namespace npp {
    namespace driver {


        std::string targetTriple(const std::string& t) {

            if (t.empty() || t == "native")
                return {};

            if (t == "x86_64-linux")
                return "x86_64-unknown-linux-gnu";

            if (t == "aarch64-linux")
                return "aarch64-unknown-linux-gnu";

            if (t == "x86_64-windows")
                return "x86_64-pc-windows-gnu";

            if (t == "aarch64-windows")
                return "aarch64-pc-windows-msvc";

            if (t == "x86_64-macos")
                return "x86_64-apple-darwin";

            if (t == "aarch64-macos")
                return "arm64-apple-darwin";

            if (t == "aarch64-android")
                return "aarch64-linux-android";

            if (t == "wasm32-wasi")
                return "wasm32-wasi";

            return t;
        }


        // After a sanitized link on Windows, the executable needs
        // clang_rt.asan_dynamic-<arch>.dll beside it (or on PATH). Locate the
        // runtime inside the compiler's resource directory and copy it next to
        // the output. Linux links the sanitizer runtimes statically via
        // -static-libsan; other targets get a diagnostic note instead.
        static void deploySanitizerRuntime(const fs::path& out,
                                           const std::string& compiler,
                                           const std::string& triple,
                                           bool quiet) {
            const bool windowsTarget =
#ifdef _WIN32
                triple.empty() || triple.find("windows") != std::string::npos;
#else
                triple.find("windows") != std::string::npos;
#endif
            if (triple.find("darwin") != std::string::npos ||
                triple.find("apple") != std::string::npos) {
                if (!quiet)
                    std::cout << "sanitize: macOS ASan dylib must be reachable via "
                                 "DYLD_LIBRARY_PATH or the compiler resource dir\n";
                return;
            }
            if (!windowsTarget)
                return;
            const std::string arch =
                triple.find("aarch64") != std::string::npos ? "aarch64" : "x86_64";
            const std::string dllName = "clang_rt.asan_dynamic-" + arch + ".dll";
            std::error_code ec;
            fs::path dir = fs::weakly_canonical(fs::path(compiler), ec).parent_path();
            if (ec)
                dir = fs::absolute(compiler, ec).parent_path();
            for (int up = 0; up < 4 && !dir.empty(); dir = dir.parent_path(), ++up) {
                const fs::path clangDir = dir / "lib" / "clang";
                if (!fs::is_directory(clangDir, ec))
                    continue;
                for (fs::directory_iterator it(clangDir, ec), end; !ec && it != end;
                     it.increment(ec)) {
                    if (ec || !it->is_directory())
                        break;
                    const fs::path dll = it->path() / "lib" / "windows" / dllName;
                    if (!fs::is_regular_file(dll, ec))
                        continue;
                    const fs::path dest = out.parent_path() / dllName;
                    fs::copy_file(dll, dest, fs::copy_options::overwrite_existing, ec);
                    if (ec) {
                        std::cout << "warning: could not copy " << dllName << " next to "
                                  << out << " (" << ec.message() << ")\n";
                        return;
                    }
                    if (!quiet)
                        std::cout << "sanitize: deployed " << dllName << " next to " << out
                                  << "\n";
                    return;
                }
            }
            std::cout << "warning: ASan runtime " << dllName << " not found near '"
                      << compiler << "'; the executable needs it on PATH at run time\n";
        }


        int compileFile(const fs::path& in,
                        const fs::path& out,
                        const std::string& target,
                        bool emitIR,
                        int opt,
                        const std::string& backend ,
                        bool quiet ,
                        bool sanitize ) {

            ModuleLoadContext loadContext;

            auto prog = loadProgram(in, loadContext);

            if (backend == "native" || backend == "auto") {
                lowerJsonBuiltinsForNative(prog, in);
                lowerCryptoBuiltinsForNative(prog, in);
            }

            SemanticAnalyzer().analyze(prog);

            if (!emitIR) {
                const bool hasMain = std::any_of(
                    prog.functions.begin(), prog.functions.end(),
                    [](const Function& fn) { return fn.name == "main"; });
                if (!hasMain)
                    throw std::runtime_error(
                        "program has no 'main' entry point; library modules "
                        "(files without fn main) can be imported but not built "
                        "as executables");
            }

            if (backend != "auto" && backend != "native" && backend != "llvm" &&
                backend != "easyasm")
                throw std::runtime_error("unknown backend: " + backend +
                                         " (expected auto|native|llvm|easyasm)");

            if (backend == "easyasm") {
#ifndef NPP_BUILD_EASYASM_ADAPTER
                throw std::runtime_error(
                    "EasyASM backend is not included in this build; configure with "
                    "-DNPP_BUILD_EASYASM_ADAPTER=ON and NPP_EASYASM_ROOT");
#else
#ifdef __linux__
                if (!target.empty() && target != "native" && target != "x86_64-linux")
                    throw std::runtime_error(
                        "EasyASM backend currently supports Linux x86-64 only");
                if (!hostIsX64())
                    throw std::runtime_error(
                        "EasyASM backend currently requires an x86-64 host");
                if (emitIR || sanitize)
                    throw std::runtime_error(
                        "EasyASM backend does not support --emit-ir or --sanitize");

                const auto generated = npp::backend::easyasm::generate(prog);
                if (!generated)
                    throw std::runtime_error(generated.error);

                fs::create_directories(out.parent_path().empty()
                    ? fs::current_path() : out.parent_path());
                fs::path objectPath = out;
                objectPath += ".easyasm.o";
                std::error_code staleObjectError;
                fs::remove(objectPath, staleObjectError);
                if (staleObjectError)
                    throw std::runtime_error(
                        "cannot remove stale EasyASM object '" + objectPath.string() +
                        "': " + staleObjectError.message());

                const auto object = npp::backend::easyasm::assemble_object(
                    generated.assembly, objectPath.string());
                if (!object) {
                    std::error_code cleanupError;
                    fs::remove(objectPath, cleanupError);
                    throw std::runtime_error(
                        "EasyASM assembler failed" +
                        (object.error_line ? " at assembly line " +
                            std::to_string(object.error_line) : std::string()) +
                        ": " + object.error);
                }

                const int linkResult = runCommand(
                    {"ld", "-o", out.string(), objectPath.string()},
                    fs::current_path(), quiet);
                std::error_code cleanupError;
                fs::remove(objectPath, cleanupError);
                if (linkResult != 0)
                    throw std::runtime_error(
                        "system linker 'ld' failed while linking EasyASM object");
                std::error_code permissionError;
                fs::permissions(out,
                    fs::perms::owner_exec | fs::perms::group_exec |
                        fs::perms::others_exec,
                    fs::perm_options::add, permissionError);
                if (permissionError)
                    throw std::runtime_error(
                        "cannot mark EasyASM output executable: " +
                        permissionError.message());
                if (!quiet)
                    std::cout << "EasyASM experimental backend: " << out << "\n";
                return 0;
#else
                throw std::runtime_error(
                    "EasyASM backend currently supports Linux x86-64 only");
#endif
#endif
            }

            // Sanitizer instrumentation requires the LLVM path: the builtin
            // native emitter produces raw machine code with no hooks for
            // ASan/UBSan runtimes.
            if (sanitize && backend == "native")
                throw std::runtime_error(
                    "--sanitize requires the LLVM backend (use --backend llvm or auto)");

            // Builtin direct machine-code backend: no LLVM, Clang, assembler,
            // or linker involved. Only used for IR-independent output; with
            // --emit-ir the LLVM IR text is requested explicitly.
            if (!emitIR && !sanitize && backend != "llvm") {
                native::NativeTarget nativeTarget = native::NativeTarget::WindowsX64;
                bool known = native::resolveTarget(target, nativeTarget);
                if ((target.empty() || target == "native") && !hostIsX64())
                    known = false;
                if (backend == "native" && !known)
                    throw std::runtime_error(
                        "builtin native backend has no emitter for target '" + target +
                        "' (x86_64 Windows/Linux and the freestanding 'kernel' target are "
                        "supported; use --backend llvm)");
                if (known) {
                    std::string reason;
                    if (native::supports(prog, reason)) {
                        const auto image = native::buildExecutable(prog, nativeTarget);
                        const fs::path parent = out.parent_path();
                        fs::create_directories(parent.empty() ? fs::current_path() : parent);
                        writeBinaryRetry(out, image.data(), image.size());
#ifndef _WIN32
                        std::error_code ec;
                        fs::permissions(out,
                                        fs::perms::owner_exec | fs::perms::group_exec |
                                            fs::perms::others_exec,
                                        fs::perm_options::add,
                                        ec);
#endif
                        if (!quiet) {
                            std::cout << "builtin native backend: " << image.size() << " bytes -> "
                                      << out << "\n";
                        }
                        return 0;
                    }
                    if (backend == "native")
                        throw std::runtime_error("[backend-unsupported] " + reason);
                }
            }

            if (sanitize && !quiet)
                std::cout << "sanitize: ASan+UBSan instrumentation via LLVM backend\n";

            CodegenOptions cg{targetTriple(target), opt};

            const auto ir = LLVMIRGenerator(cg).generate(prog);

            fs::create_directories(out.parent_path().empty() ? fs::current_path()
                                                             : out.parent_path());

            fs::path irPath = out;

            irPath += ".ll";

            std::ofstream irf(irPath, std::ios::binary);

            if (!irf)
                throw std::runtime_error("cannot write " + irPath.string());

            irf << ir;

            irf.close();

            if (emitIR) {

                std::cout << ir;

                return 0;
            }
            // Select the native backend without requiring a global compiler install.
            // NPP_CXX explicitly overrides discovery; packaged builds place the
            // Zig-backed clang++ wrapper beside npp-core.exe.
            std::string nativeCompiler;
            if (const char* configured = std::getenv("NPP_CXX"); configured && *configured) {
                nativeCompiler = configured;
            } else {
                std::vector<fs::path> candidates;
                if (!gExecutable.empty()) {
                    const fs::path executableDir = fs::weakly_canonical(gExecutable).parent_path();
                    candidates.push_back(executableDir / "clang++.cmd");
                    candidates.push_back(executableDir / "clang++.exe");
                    candidates.push_back(executableDir / "clang++");
                    candidates.push_back(executableDir / "../bin/clang++.cmd");
                    candidates.push_back(executableDir / "../bin/clang++.exe");
                    candidates.push_back(executableDir / "../bin/clang++");
                    candidates.push_back(executableDir / "../toolchain/clang++.cmd");
                }
                for (const auto& candidate : candidates) {
                    std::error_code ec;
                    if (fs::is_regular_file(candidate, ec)) {
                        nativeCompiler = fs::absolute(candidate, ec).string();
                        if (!ec)
                            break;
                        nativeCompiler = candidate.string();
                        break;
                    }
                }
                // On development machines and Linux/macOS package managers, PATH
                // remains a supported fallback. The official Windows portable
                // package works from its bundled backend before reaching this path.
                if (nativeCompiler.empty())
                    nativeCompiler = "clang++";
            }

            std::vector<std::string> backendArgv;
            backendArgv.push_back(nativeCompiler);
            backendArgv.push_back("-std=c++20");
            backendArgv.push_back("-Wno-override-module");
#ifdef _WIN32
            // Quiet MSVC CRT deprecation noise from supported C stdlib calls in runtime.cpp.
            backendArgv.push_back("-D_CRT_SECURE_NO_WARNINGS");
#endif

#ifdef __linux__
            backendArgv.push_back("-ldl");
#endif
#ifdef _WIN32
            // shell32.lib for CommandLineToArgvW used by npp_os_args_*
            backendArgv.push_back("-lshell32");
#endif
            if (!target.empty() && target != "native")
                backendArgv.push_back("--target=" + targetTriple(target));

            backendArgv.push_back(irPath.string());
            backendArgv.push_back(runtimeSource().string());
            backendArgv.push_back("-O" + std::to_string(opt));
            if (sanitize) {
                backendArgv.push_back("-fsanitize=address,undefined");
                backendArgv.push_back("-fno-omit-frame-pointer");
                backendArgv.push_back("-g");
                const std::string sanTriple = targetTriple(target);
#ifdef __linux__
                const bool linuxSan = sanTriple.find("linux") != std::string::npos ||
                                      sanTriple.empty();
#else
                const bool linuxSan = sanTriple.find("linux") != std::string::npos;
#endif
                if (linuxSan)
                    backendArgv.push_back("-static-libsan");
            }
            backendArgv.push_back("-o");
            backendArgv.push_back(out.string());

            // runCommand() launches the backend directly (CreateProcessW /
            // fork+exec) without a shell, so paths with spaces work and no
            // command interpreter is required.
            const int rc = runCommand(backendArgv);
            if (rc != 0) {
                throw std::runtime_error(
                    "native backend failed using '" + nativeCompiler +
                    "'; check the bundled toolchain, NPP_CXX override, or target sysroot");
            }

            if (sanitize)
                deploySanitizerRuntime(out, nativeCompiler, targetTriple(target), quiet);

            return 0;
        }

    } // namespace driver
} // namespace npp
