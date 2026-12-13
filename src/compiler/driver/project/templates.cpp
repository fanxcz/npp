#include "driver/driver_internal.hpp"

namespace npp {
    namespace driver {

        fs::path templateDirectory(const std::string& templ) {
            const std::string name = "templates/" + templ;
            const fs::path root = sourceDataRoot();
            if (!root.empty() && fs::is_directory(root / "examples" / name))
                return root / "examples" / name;
            if (!gExecutable.empty()) {
                const fs::path bin = fs::weakly_canonical(gExecutable).parent_path();
                const fs::path paths[] = {bin / "project-templates" / templ,
                                          bin / "share/npp/project-templates" / templ,
                                          bin / "../examples/templates" / templ};
                for (const auto& p : paths)
                    if (fs::is_directory(p))
                        return p;
            }
            return {};
        }

        void writeProjectManifest(const fs::path& dir,
                                  const std::string& name,
                                  const std::string& templ) {

            std::ofstream(dir / "npp.toml")
                << "[package]\n"
                << "name = \"" << name << "\"\n"
                << "version = \"" << kVersion << "\"\n"
                << "edition = \"2026\"\n\n"
                << "[build]\n"
                << "entry = \"src/main.npp\"\n"
                << "artifact = \"" << name << "\"\n"
                << "target = \"native\"\n\n"
                << "[window]\n"
                << "width = 1280\nheight = 720\ntitle = \"" << name << "\"\n\n"
                << "[assets]\ntextures = \"assets/textures\"\naudio = \"assets/audio\"\nmodels = "
                   "\"assets/models\"\nfonts = \"assets/fonts\"\nscenes = \"scenes\"\n\n"
                << "[project]\ntemplate = \"" << templ << "\"\n";
        }

        fs::path sourceDataRoot() {

#ifdef NPP_SOURCE_ROOT
            const fs::path sourceRoot = NPP_SOURCE_ROOT;

            if (fs::exists(sourceRoot / "examples/assets") ||
                fs::exists(sourceRoot / "examples/templates"))
                return sourceRoot;

#endif
            if (!gExecutable.empty()) {

                const auto bin = fs::weakly_canonical(gExecutable).parent_path();

                const fs::path candidates[] = {
                    fs::current_path(), bin, bin / "..", bin / "../..", bin / "../share/npp"};

                for (const auto& p : candidates) {

                    if (fs::exists(p / "examples/assets") || fs::exists(p / "assets") ||
                        fs::exists(p / "examples/templates"))
                        return fs::weakly_canonical(p);
                }
            }
            return fs::current_path();
        }

        void seedAssets(const fs::path& dir) {

            const fs::path sourceRoot = sourceDataRoot();

            const fs::path assetRoot = fs::exists(sourceRoot / "examples/assets")
                                           ? sourceRoot / "examples/assets"
                                           : sourceRoot / "assets";

            const std::vector<std::pair<fs::path, fs::path>> assets = {

                {assetRoot / "beep.wav", dir / "assets/audio/beep.wav"},
                {assetRoot / "cube.obj", dir / "assets/models/cube.obj"},
                {assetRoot / "sprite_sheet.bmp", dir / "assets/textures/sprite_sheet.bmp"}};

            for (const auto& [src, dst] : assets) {

                if (fs::exists(src)) {

                    std::error_code ec;

                    fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
                }
            }
        }

        int initProject(const fs::path& dir,
                        const std::string& name,
                        const std::string& templ,
                        bool failIfNonEmpty) {

            if (fs::exists(dir / "npp.toml")) {

                if (failIfNonEmpty)
                    throw std::runtime_error("project already exists: " + dir.string());

            } else if (failIfNonEmpty && fs::exists(dir) && !fs::is_empty(dir)) {

                throw std::runtime_error("directory is not empty: " + dir.string());
            }
            fs::create_directories(dir / "src");

            fs::create_directories(dir / "assets/textures");

            fs::create_directories(dir / "assets/audio");

            fs::create_directories(dir / "assets/models");

            fs::create_directories(dir / "assets/fonts");

            fs::create_directories(dir / "scenes");

            const fs::path templateDir = templateDirectory(templ);
            if (!templateDir.empty()) {
                for (const auto& entry : fs::directory_iterator(templateDir)) {
                    const fs::path target = dir / entry.path().filename();
                    if (!fs::exists(target))
                        fs::copy(entry.path(), target, fs::copy_options::recursive);
                }
            }

            const fs::path templatePath =
                templateDir.empty() ? templateSource(templ) : templateDir / "script.npp";

            const std::string source = templatePath.empty()
                                           ? "fn main() { print(\"Hello from N++!\") }\n"
                                           : readFile(templatePath);

            if (!fs::exists(dir / "src/main.npp"))
                std::ofstream(dir / "src/main.npp") << source;

            if (!fs::exists(dir / "scenes/main.nxs")) {

                std::ofstream(dir / "scenes/main.nxs") << "NXS1\nscene = Main\nversion = 1\n";
            }
            writeProjectManifest(dir, name.empty() ? dir.filename().string() : name, templ);

            seedAssets(dir);

            std::ofstream(dir / ".gitignore") << "build/\n*.ll\n*.o\n.cache/\n";

            std::ofstream(dir / "README.md")
                << "# " << (name.empty() ? dir.filename().string() : name) << "\n\n"
                << "Generated by N++ " << kVersion << " (`" << templ << "` template).\n\n"
                << "Build: `npp build`\n"
                << "Run: `npp run`\n"
                << "Check: `npp check`\n"
                << "Assets: `npp assets`\n"
                << "Info: `npp info`\n";

            return 0;
        }

    } // namespace driver
} // namespace npp
