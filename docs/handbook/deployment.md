# Deployment

N++ is distributed as a portable archive with a checksum sidecar, as a Windows installer, and as source. This page covers installing a released toolchain, verifying what you downloaded, pinning versions in automation, building from a reviewed revision, and shipping N++ scripts with an application. Start with the [installation guide](../getting-started/installation.md) for platform prerequisites.

## Release artifacts

Pushing a `v*` tag runs `.github/workflows/release.yml`, which builds, smoke-tests, stages and publishes three platform assets:

| Asset | Platform | Extra artifact |
|---|---|---|
| `npp-linux-x86_64.tar.gz` | Linux x86-64 | `.sha256` sidecar |
| `npp-windows-x86_64.zip` | Windows x86-64 | `.sha256` sidecar and NSIS installer |
| `npp-macos-arm64.tar.gz` | macOS Apple Silicon | `.sha256` sidecar |

The Windows installer is named `npp-setup-<version>-windows-x86_64.exe` and has its own `.sha256` file. It installs into `%LOCALAPPDATA%\Programs\N++`, adds `bin` to the user `PATH`, creates Start-menu shortcuts and registers `.npp` files. Archive contents are `bin/npp` plus `share/npp/`, which holds the runtime, standard library, templates and assets.

## Verify a checksum manually

Download the archive and its sidecar from the same GitHub Release. A checksum proves that bytes did not change after publication; it does not prove which source revision produced them.

```bash
# Linux
sha256sum -c npp-linux-x86_64.tar.gz.sha256
```

```bash
# macOS
shasum -a 256 -c npp-macos-arm64.tar.gz.sha256
```

```powershell
# Windows
$expected = (Get-Content .\npp-windows-x86_64.zip.sha256).Split(' ')[0]
$actual = (Get-FileHash .\npp-windows-x86_64.zip -Algorithm SHA256).Hash.ToLowerInvariant()
if ($actual -ne $expected) { throw 'checksum mismatch' }
```

Compare the expected value from the file next to the asset you downloaded. Do not fetch a binary from one mirror and a checksum from another. The [reproducible builds guide](../reproducible-builds.md) explains what a matching hash does and does not establish.

## Install with the provided scripts

The one-line installers download the latest release, select the asset for the host, and extract it under a prefix:

```bash
# Linux / macOS
curl -fsSL https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/install.sh | bash
```

```powershell
# Windows (PowerShell)
irm https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/install.ps1 | iex
```

`install.sh` needs `curl`, `tar` and Python for JSON parsing. It treats a missing checksum sidecar as a hard failure and never executes an unverified archive. `install.ps1` also checks SHA-256 when a sidecar is available, but a missing sidecar is caught as a non-fatal web exception and the install continues; verify manually with the PowerShell command above when you require strict checking.

Pin a tag and choose an install root through environment variables:

```bash
export NPP_VERSION=v2.0.4
export NPP_PREFIX="$HOME/.local/npp"
curl -fsSL https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/install.sh | bash
```

```powershell
$env:NPP_VERSION = 'v2.0.4'
$env:NPP_PREFIX = Join-Path $env:LOCALAPPDATA 'NPP'
irm https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/install.ps1 | iex
```

On Unix the default prefix is `~/.local/npp`; on Windows it is `%LOCALAPPDATA%\NPP`. The scripts print the `PATH` update they cannot apply for the current shell.

## PATH and manual layout

Unix shells need an explicit line in `~/.bashrc`, `~/.zshrc` or an equivalent profile:

```bash
export PATH="$HOME/.local/npp/bin:$PATH"
npp --version
npp doctor
```

The Windows script writes `bin` to the user `PATH` idempotently; restart the terminal before using `npp`. The NSIS installer does the same and removes its entry when uninstalled.

For a manual install, extract the archive so `bin/npp` and `share/npp/` remain siblings; imports of `std.*` resolve from the installed or portable `stdlib/` directory. Do not move the executable away from its `share/npp/` tree unless you also relocate that tree.

```bash
mkdir -p "$HOME/.local/npp"
tar -xzf npp-linux-x86_64.tar.gz -C "$HOME/.local/npp"
"$HOME/.local/npp/bin/npp" self-test
```

## Building from source

A source build lets you test a reviewed commit or a patched compiler. CMake 3.25 or newer is needed for the checked-in presets; with CMake 3.20–3.24 configure explicitly with `cmake -S . -B build -G Ninja -DNPP_BUILD_TESTS=ON`.

```bash
git clone https://github.com/fanxcz/nplusplus.git
cd nplusplus
git checkout v2.0.4
cmake --preset=release
cmake --build --preset=release
ctest --test-dir build --output-on-failure
./build/npp doctor --json
```

`cmake --install build` installs system-wide when that is what you want. Clang and LLVM are required for the broader language path; supported built-in-native-subset programs do not need them. SDL2 development libraries are optional but graphics and audio features are limited without them. See [CMake integration](../build/cmake.md) and [building from source](../development/building.md).

## Pin versions in CI

Cache by version string and reuse the verified prefix across jobs:

```bash
set -euo pipefail
NPP_VERSION=v2.0.4
NPP_PREFIX="$PWD/.cache/npp/$NPP_VERSION"
mkdir -p "$(dirname "$NPP_PREFIX")"
if [ ! -x "$NPP_PREFIX/bin/npp" ]; then
  curl -fsSL https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/install.sh \
    | NPP_VERSION="$NPP_VERSION" NPP_PREFIX="$NPP_PREFIX" bash
fi
"$NPP_PREFIX/bin/npp" --version
"$NPP_PREFIX/bin/npp" self-test
```

Store the cache key on the tag, not on a moving branch name. If your CI system cannot persist a cache, run the installer each job and let its checksum step validate the download.

## Shipping N++ scripts with an app

Treat the language runtime as part of the application bundle. Ship `bin/npp` and the matching `share/npp/` tree, keep them together, and test the packaged program from a directory that is not the source checkout. `import std.fs` resolves against the installed standard library; a script that assumes the repository root will fail on a user machine.

Resources are not copied automatically for every custom file. Put assets, scenes and fonts in known relative locations, verify paths from the launch directory, and use `--backend llvm` for modules that need host libraries such as SQLite, `curl` or SDL2. A small launch script should call the bundled executable by absolute path so it does not depend on the user's `PATH`. Keep the MIT license notice with distributed copies; see [project structure](../getting-started/project-structure.md) and [applications](../applications.md).

## Update, uninstall and roll back

Re-run the installer with a different `NPP_VERSION` to update. Because each prefix is self-contained, you can keep the previous directory and switch a symbolic link or `PATH` entry if a new release breaks a build. Confirm with `npp --version`; old binaries earlier in `PATH` are a common reason an update appears to do nothing.

```bash
NPP_PREFIX="$HOME/.local/npp" \
  bash -c 'curl -fsSL https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/uninstall.sh | bash'
```

```powershell
$env:NPP_PREFIX = Join-Path $env:LOCALAPPDATA 'NPP'
irm https://raw.githubusercontent.com/fanxcz/nplusplus/main/scripts/uninstall.ps1 | iex
```

Both uninstall scripts remove the prefix and remind you to clean up a manually added `PATH` entry. The Windows NSIS uninstall shortcut also removes its own `PATH` prefix and Start-menu links. Review [release notes](../releases/v2.0.4.md) before changing versions so you know which backend coverage moved.

## Troubleshooting

| Symptom | Check |
|---|---|
| `npp: command not found` | `PATH` ordering; open a new terminal after the Windows installer |
| Checksum mismatch | Re-download both files from one release; do not bypass verification |
| `curl is required` | Install `curl`; the Unix installer stops without it |
| No macOS x86_64 build | Use the arm64 build under Rosetta or build from source |
| `Clang not found` | Run `npp doctor`; set `NPP_CXX` or use a program inside the native subset |
| Graphics fail to start | Install SDL2 runtime libraries or rebuild with SDL2 development packages |
| `.npp` double-click does nothing | Re-run `scripts/set-file-icon.ps1` or `scripts/set-file-icon.sh` |
| Version output stays old | Another `npp` earlier in `PATH`; run the absolute installed path |
