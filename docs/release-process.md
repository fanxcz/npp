# Release and CI maintenance

The main development candidate must pass all checks in scripts/main_release_gate.py. Every main revision runs the required workflows; packaging waits up to 30 minutes for exact-SHA checks and fails on missing/failed checks. A moved main SHA is not published. Existing release tags are immutable.

Formatting checks retain the known 4.0 source baseline, not just the latest commit. If the C++ format check fails, the quality workflow produces clang-format-repair. If Linux CTest fails, the build workflow runs the real compiler formatter and produces npp-format-repair. Review and apply the patch only to the same revision, then run all checks again. Diagnostic jobs do not turn a failing job green or push automated changes.

The 4.0 development prerelease contains three compiler archives, a Windows NSIS installer, three Studio archives, a Studio Windows installer and a source ZIP. The release job downloads the draft assets and verifies all SHA-256 sums before publication. Stable tags need separate hardware and release validation. [Installation](getting-started/installation.md) · [Russian setup](getting-started/installation.ru.md) · [Actions](https://github.com/fanxcz/npp/actions) · [Releases](https://github.com/fanxcz/npp/releases).
