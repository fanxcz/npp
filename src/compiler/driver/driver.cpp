#include "driver/driver_internal.hpp"
#include <cstdlib>
#include "backend/embedded_c.hpp"
#include "interp/interp.hpp"
#include "jit/jit.hpp"
#include "vm/vm.hpp"

#ifdef NPP_BUILD_EASYASM_ADAPTER
#include "easyasm_ir.hpp"
#endif

namespace npp {

    int run(int argc, char** argv) {
        using namespace driver;

        try {

            gExecutable = argc > 0 ? fs::absolute(argv[0]) : fs::path();

            if (argc < 2)
                return commandRepl();
            const std::string firstArg = argv[1];
            std::string firstExtension = fs::path(firstArg).extension().string();
            std::transform(firstExtension.begin(),
                           firstExtension.end(),
                           firstExtension.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            const bool directFileInvocation = (firstExtension == ".npp");
            const std::string cmd = directFileInvocation ? "run" : firstArg;

            if (cmd == "repl")
                return commandRepl(argc > 2 && std::string(argv[2]) == "--interp");

            if (cmd == "help" || cmd == "--help") {
                usage();
                return 0;
            }
            if (cmd == "version" || cmd == "--version") {

                std::cout << "N++ " << kVersion
                          << " (C++20/LLVM IR + Native Graphics/Audio/Game Runtime)\n";

                return 0;
            }
            const bool archiveCommand =
                cmd == "pkg" && argc >= 3 && std::string(argv[2]) == "archive";
            if (cmd == "embedded" || archiveCommand) {
                if (argc < 3)
                    throw std::runtime_error(
                        "usage: npp embedded <boards|build|flash|monitor|inspect|debug|simulate>");
                const std::string action = argv[2];
                if (!archiveCommand && action != "boards" && action != "build" &&
                    action != "flash" && action != "monitor" && action != "inspect" &&
                    action != "debug" && action != "simulate" && action != "--help")
                    throw std::runtime_error("unknown embedded command: " + action);
                auto executable = gExecutable;
                if (!fs::path(argv[0]).has_parent_path()) {
                    if (const char* path = std::getenv("PATH")) {
#ifdef _WIN32
                        constexpr char separator = ';';
#else
                        constexpr char separator = ':';
#endif
                        std::istringstream directories(path);
                        std::string directory;
                        while (std::getline(directories, directory, separator)) {
                            auto candidate = fs::path(directory) / argv[0];
#ifdef _WIN32
                            if (!candidate.has_extension())
                                candidate += ".exe";
#endif
                            if (fs::is_regular_file(candidate)) {
                                executable = candidate;
                                break;
                            }
                        }
                    }
                }
                executable = fs::canonical(executable);
                auto root = executable.parent_path().parent_path();
                // Multi-config CMake puts npp in build/<configuration>/.
                if (fs::is_regular_file(root / "CMakeCache.txt") &&
                    fs::is_regular_file(root.parent_path() / "native" / "embedded.py"))
                    root = root.parent_path();
                const auto script =
                    root / "native" / (archiveCommand ? "pkg_archive.py" : "embedded.py");
                if (!fs::is_regular_file(script))
                    throw std::runtime_error("Python helper missing from compiler package: " +
                                             script.string());
#ifdef _WIN32
                const auto local = root / "python" / "python.exe";
                const std::string python =
                    fs::is_regular_file(local) ? local.string() : "python.exe";
#else
                const std::string python = "python3";
#endif
                std::vector<std::string> args{python, script.string()};
                if (!archiveCommand) {
                    args.emplace_back("--compiler");
                    args.emplace_back(executable.string());
                }
                for (int i = archiveCommand ? 3 : 2; i < argc; ++i)
                    args.emplace_back(argv[i]);
                if (archiveCommand && argc >= 4 &&
                    (std::string(argv[3]) == "install" || std::string(argv[3]) == "get" ||
                     std::string(argv[3]) == "fetch")) {
                    args.emplace_back("--compiler");
                    args.emplace_back(executable.string());
                }
                return runCommand(args);
            }
            if (cmd == "build-s3") {
                if (argc != 3 && argc != 4)
                    throw std::runtime_error("usage: npp build-s3 file.npp [output-directory]");
                if (!fs::path(argv[0]).has_parent_path())
                    throw std::runtime_error("invoke build-s3 with an explicit compiler path");
                const auto source = fs::absolute(argv[2]);
                if (!fs::is_regular_file(source) || source.extension() != ".npp")
                    throw std::runtime_error("build-s3 requires an existing .npp source");
                const auto root = fs::canonical(gExecutable).parent_path().parent_path();
                const auto sdk = root / "native" / "native.py";
                if (!fs::is_regular_file(sdk))
                    throw std::runtime_error("native/native.py missing from compiler package");
#ifdef _WIN32
                const auto local = root / "python" / "python.exe";
                const std::string python =
                    fs::is_regular_file(local) ? local.string() : "python.exe";
#else
                const std::string python = "python3";
#endif
                const auto out =
                    argc == 4 ? fs::absolute(argv[3]) : fs::current_path() / "build/s3";
                return runCommand({python,
                                   sdk.string(),
                                   "--compiler",
                                   gExecutable.string(),
                                   "--out",
                                   out.string(),
                                   source.string()});
            }
            if (cmd == "emit-embedded-c") {
                if (argc != 3)
                    throw std::runtime_error("usage: npp emit-embedded-c file.npp");
                emitEmbeddedC(argv[2]);
                return 0;
            }

            if (cmd == "targets") {

                std::cout
                    << "native\nx86_64-linux\naarch64-linux\nx86_64-windows\naarch64-windows\n"
                       "x86_64-macos\naarch64-macos\naarch64-android\nwasm32-wasi\nkernel\n"
                       "\nbuiltin native backend (no external toolchain):\n"
                       "  x86_64-windows: PE32+ console executable\n"
                       "  x86_64-linux:   ELF64 executable\n"
                       "  kernel:         freestanding Multiboot2 ELF64 kernel (QEMU)\n"
                       "  native:         host default (x86-64 hosts only)\n";

                return 0;
            }

            if (cmd == "new") {

                if (argc < 3)
                    throw std::runtime_error("new requires a project name");

                std::string templ = "cli";

                for (int i = 3; i < argc; ++i) {

                    const std::string a = argv[i];

                    if (a == "--template" && i + 1 < argc)
                        templ = argv[++i];

                    else if (a.rfind("--template=", 0) == 0)
                        templ = a.substr(11);

                    else
                        throw std::runtime_error("unknown option: " + a);
                }
                if (templ != "cli" && templ != "app" && templ != "game" && templ != "3d" &&
                    templ != "paint" && templ != "server" && templ != "library" &&
                    templ != "embed" && templ != "raylib" && templ != "godot")
                    throw std::runtime_error("unknown template: " + templ);

                const fs::path projectPath = fs::absolute(argv[2]);

                return initProject(projectPath, projectPath.filename().string(), templ, true);
            }

            if (cmd == "init") {

                std::string templ = "cli";

                for (int i = 2; i < argc; ++i) {

                    const std::string a = argv[i];

                    if (a == "--template" && i + 1 < argc)
                        templ = argv[++i];

                    else if (a.rfind("--template=", 0) == 0)
                        templ = a.substr(11);

                    else
                        throw std::runtime_error("unknown option: " + a);
                }
                if (templ != "cli" && templ != "app" && templ != "game" && templ != "3d" &&
                    templ != "paint" && templ != "server" && templ != "library" &&
                    templ != "embed" && templ != "raylib" && templ != "godot")
                    throw std::runtime_error("unknown template: " + templ);

                const fs::path root = fs::current_path();

                return initProject(root, root.filename().string(), templ, false);
            }

            if (cmd == "info") {
                if (argc != 2)
                    throw std::runtime_error("info does not accept arguments");
                return commandInfo();
            }

            if (cmd == "assets") {
                if (argc != 2)
                    throw std::runtime_error("assets does not accept arguments");
                return commandAssets();
            }

            if (cmd == "clean") {
                if (argc != 2)
                    throw std::runtime_error("clean does not accept arguments");
                return commandClean();
            }

            if (cmd == "doctor") {
                bool json = false;
                for (int i = 2; i < argc; ++i) {
                    const std::string option = argv[i];
                    if (option == "--json")
                        json = true;
                    else
                        throw std::runtime_error("unknown doctor option: " + option);
                }
                return commandDoctor(json);
            }

            if (cmd == "self-test")
                return commandSelfTest();

            if (cmd == "explain-backend") {
                if (argc < 3)
                    throw std::runtime_error("explain-backend requires a source file (usage: npp "
                                             "explain-backend file.npp [--target TRIPLE])");
                std::string target = "native";
                for (int i = 3; i < argc; ++i) {
                    const std::string option = argv[i];
                    if (option == "--target" && i + 1 < argc)
                        target = argv[++i];
                    else if (option.rfind("--target=", 0) == 0)
                        target = option.substr(9);
                    else
                        throw std::runtime_error("unknown explain-backend option: " + option);
                }
                return commandExplainBackend(resolveInput(argv[2]), target);
            }

            if (cmd == "fmt" || cmd == "format") {
                bool checkOnly = false;
                bool allFiles = false;
                std::string input;
                for (int i = 2; i < argc; ++i) {
                    const std::string option = argv[i];
                    if (option == "--check")
                        checkOnly = true;
                    else if (option == "--all")
                        allFiles = true;
                    else if (!option.empty() && option.front() == '-')
                        throw std::runtime_error("unknown fmt option: " + option);
                    else if (input.empty())
                        input = option;
                    else
                        throw std::runtime_error("fmt accepts only one source file");
                }
                if (allFiles) {
                    if (!input.empty())
                        throw std::runtime_error(
                            "fmt --all does not accept a source-file argument");
                    return commandFmtAll(checkOnly);
                }
                return commandFmt(resolveInput(input), checkOnly);
            }
            if (cmd == "lint") {
                std::string input;
                for (int i = 2; i < argc; ++i) {
                    const std::string option = argv[i];
                    if (!option.empty() && option.front() == '-')
                        throw std::runtime_error("unknown lint option: " + option);
                    if (!input.empty())
                        throw std::runtime_error("lint accepts only one source file");
                    input = option;
                }
                return commandLint(resolveInput(input));
            }
            if (cmd == "doc") {
                if (argc != 2)
                    throw std::runtime_error("doc does not accept arguments");
                return commandDoc();
            }

            if (cmd == "bench") {
                std::string input;
                int runs = 5;
                const auto parsePositiveRuns = [](const std::string& value) {
                    int parsed = 0;
                    std::size_t consumed = 0;
                    try {
                        parsed = std::stoi(value, &consumed);
                    } catch (const std::exception&) {
                        throw std::runtime_error("bench --runs expects a positive integer");
                    }
                    if (consumed != value.size() || parsed <= 0)
                        throw std::runtime_error("bench --runs expects a positive integer");
                    return parsed;
                };

                for (int i = 2; i < argc; ++i) {
                    const std::string option = argv[i];
                    if (option == "--runs") {
                        if (i + 1 >= argc)
                            throw std::runtime_error("bench --runs requires a value");
                        runs = parsePositiveRuns(argv[++i]);
                    } else if (option.rfind("--runs=", 0) == 0) {
                        runs = parsePositiveRuns(option.substr(7));
                    } else if (!option.empty() && option.front() == '-') {
                        throw std::runtime_error("unknown bench option: " + option);
                    } else if (input.empty()) {
                        input = option;
                    } else {
                        throw std::runtime_error("bench accepts only one source file");
                    }
                }
                return commandBench(resolveInput(input), runs);
            }
            if (cmd == "test") {
                if (argc != 2)
                    throw std::runtime_error("test does not accept arguments");
                return commandTest();
            }

            if (cmd == "export") {
                std::vector<std::string> args;
                for (int i = 2; i < argc; ++i)
                    args.emplace_back(argv[i]);
                return commandExport(args);
            }

            if (cmd == "editor") {

                bool gui = false;
                for (int i = 2; i < argc; ++i)
                    if (std::string(argv[i]) == "--gui")
                        gui = true;

                if (!gui)
                    return commandEditor();

                const auto tpl = templateSource("editor");
                if (tpl.empty())
                    throw std::runtime_error("built-in editor template not found");

                const auto out = fs::temp_directory_path() / "npp-editor";
                compileFile(tpl, out, "native", false, 2);

                return runCommand({out.string()});
            }
            if (cmd == "lsp")
                return commandLsp();

            if (cmd == "pkg") {
                std::vector<std::string> args;
                for (int i = 2; i < argc; ++i)
                    args.emplace_back(argv[i]);
                return commandPkg(args);
            }

            if (cmd == "check") {

                std::string backend = "auto";
                std::string inputArgument;
                for (int i = 2; i < argc; ++i) {
                    const std::string option = argv[i];
                    if (option == "--backend" && i + 1 < argc)
                        backend = argv[++i];
                    else if (option.rfind("--backend=", 0) == 0)
                        backend = option.substr(10);
                    else if (option.rfind("-", 0) == 0)
                        throw std::runtime_error("unknown check option: " + option);
                    else if (inputArgument.empty())
                        inputArgument = option;
                    else
                        throw std::runtime_error("check accepts only one source file");
                }
                if (backend != "auto" && backend != "native" && backend != "llvm" &&
                    backend != "easyasm")
                    throw std::runtime_error("unknown backend: " + backend +
                                             " (expected auto|native|llvm|easyasm)");

                const auto in = resolveInput(inputArgument);

                ModuleLoadContext loadContext;

                auto prog = loadProgram(in, loadContext);

                if (backend == "native") {
                    lowerJsonBuiltinsForNative(prog, in);
                    lowerCryptoBuiltinsForNative(prog, in);
                }

                SemanticAnalyzer().analyze(prog);

                // Backend capability errors are reported with a dedicated code
                // so editors and CI can distinguish them from invalid source.
                if (backend == "native") {
                    std::string reason;
                    if (!native::supports(prog, reason)) {
                        std::cerr << "error[NX3001]: " << reason << "\n";
                        return 2;
                    }
                } else if (backend == "easyasm") {
#ifndef NPP_BUILD_EASYASM_ADAPTER
                    throw std::runtime_error(
                        "EasyASM backend is not included in this build; configure with "
                        "-DNPP_BUILD_EASYASM_ADAPTER=ON and NPP_EASYASM_ROOT");
#else
                    const auto lowered = npp::backend::easyasm::ir::lower(prog);
                    if (!lowered) {
                        std::cerr << "error[NX3001]: " << lowered.error << "\n";
                        return 2;
                    }
#endif
                }

                std::cout << "check: OK\n";

                return 0;
            }

            if (cmd == "build" || cmd == "run") {

                int argi = directFileInvocation ? 1 : 2;

                std::string input;

                if (argi < argc && argv[argi][0] != '-')
                    input = argv[argi++];

                ProjectConfig cfg;

                bool hasProject = false;

                try {
                    cfg = loadProject();
                    hasProject = true;
                } catch (...) {}
                const auto in = resolveInput(input);

                std::string target = hasProject && input.empty() ? cfg.target : "native";

                std::string explicitOutput;

                bool emitIR = false;

                bool release = false;

                bool useInterp = false;
                bool useVM = cmd == "run" && !directFileInvocation;
                bool useJIT = false;
                bool explicitRunMode = false;
                bool explicitBackend = false;
                bool sanitize = false;

                std::string backend = "auto";

                for (int i = argi; i < argc; ++i) {

                    const std::string a = argv[i];

                    if (a == "--emit-ir")
                        emitIR = true;

                    else if (a == "--release")
                        release = true;

                    else if (a == "--sanitize")
                        sanitize = true;

                    else if (a == "--interp" || a == "--interp=tree") {
                        explicitRunMode = true;
                        useInterp = true;
                        useVM = false;
                    }

                    else if (a == "--vm") {
                        explicitRunMode = true;
                        useVM = true;
                        useInterp = false;
                    }

                    else if (a == "--jit") {
                        explicitRunMode = true;
                        useJIT = true;
                        useVM = true;
                        useInterp = false;
                    }

                    else if (a == "--compile") {
                        explicitRunMode = true;
                        useInterp = false;
                        useVM = false;
                    }

                    else if (a == "-o" && i + 1 < argc)
                        explicitOutput = argv[++i];

                    else if (a.rfind("--target=", 0) == 0)
                        target = a.substr(9);

                    else if (a == "--target" && i + 1 < argc)
                        target = argv[++i];

                    else if (a.rfind("--backend=", 0) == 0) {
                        backend = a.substr(10);
                        explicitBackend = true;
                    }

                    else if (a == "--backend" && i + 1 < argc) {
                        backend = argv[++i];
                        explicitBackend = true;
                    }

                    else
                        throw std::runtime_error("unknown option: " + a);
                }

                // An explicit backend request means "compile with this
                // backend". Keep explicitly selected VM/interpreter/JIT modes
                // authoritative when the caller asks for one.
                if (explicitBackend && !explicitRunMode) {
                    useVM = false;
                    useInterp = false;
                }

                if (useJIT && !jit::available())
                    throw std::runtime_error("[backend-unsupported] JIT is not built (configure "
                                             "with -DNPP_ENABLE_JIT=ON)");

                if ((useInterp || useVM) && cmd == "run") {
                    ModuleLoadContext interpContext;
                    auto interpProgram = loadProgram(in, interpContext);
                    SemanticAnalyzer().analyze(interpProgram);
                    if (useVM)
                        (void)vm::run(vm::compile(interpProgram));
                    else
                        (void)interp::Interp(interpProgram).run();
                    return 0;
                }

                const std::string resolvedTriple = targetTriple(target);
                bool windowsTarget = false;
#ifdef _WIN32
                windowsTarget = target.empty() || target == "native" ||
                                resolvedTriple.find("windows") != std::string::npos;
#else
                windowsTarget = resolvedTriple.find("windows") != std::string::npos;
#endif

                const auto out = defaultOutput(in, explicitOutput, release, windowsTarget);

                const int rc =
                    compileFile(in, out, target, emitIR, release ? 3 : 2, backend, false, sanitize);

                if (rc == 0 && windowsTarget)
                    deployRuntimeLibraries(out);

                if (cmd == "run" && rc == 0) {
                    // An explicit source file runs from the directory the command
                    // was invoked in; `npp run` without a file runs from the
                    // project root so relative assets keep resolving there.
                    const fs::path root = input.empty()
                                              ? (hasProject ? cfg.root : fs::current_path())
                                              : fs::current_path();
                    return launchExecutable(out, root);
                }
                std::cout << "build: OK -> " << out << "\n";

                return rc;
            }

            usage();

            return 1;

        } catch (const std::exception& e) {

            std::cerr << formatDiagnostic(e) << "\n";

            return 2;
        }
    }
} // namespace npp
