# std.platform

Cross-platform detection and path helpers for N++ programs that ship as one
source file on Windows, Linux and macOS.

The module is implemented entirely in N++ on top of the portable `env` and
`os.args_*` builtins and `std.fs`. It does not require new C++ runtime
functions, and it keeps working under the native, LLVM, interpreter and VM
execution modes.

```npp
import std.platform
import std.fs

fn main() {
    let save = platform_save_path("my-game", "save.dat")
    if fs_exists(save) {
        print("Loading " + save)
    }
    print(platform_os() + " / " + platform_arch())
}
```

## Detection

| Function | Result |
|---|---|
| `platform_os()` | `"windows"`, `"linux"`, `"macos"` or `"unknown"` |
| `platform_is_windows()` | Shortcut for the Windows check |
| `platform_is_linux()` | Shortcut for the Linux check |
| `platform_is_macos()` | Shortcut for the macOS check |
| `platform_is_unix()` | True for Linux or macOS |
| `platform_arch()` | `"x86_64"`, `"arm64"` or `"unknown"` |

Detection uses `OS`, `OSTYPE` and `APPDATA` first, then the presence of
`/System/Library` (macOS) and `/proc` (Linux). Always handle `"unknown"` in
shipping code.

## Paths and text

| Function | Result |
|---|---|
| `platform_path_sep()` | `"\\"` on Windows, `"/"` elsewhere |
| `platform_newline()` | `"\r\n"` on Windows, `"\n"` elsewhere |
| `platform_join(a, b)` | Joins without doubling existing separators |
| `platform_normalize_path(p)` | Converts backslashes to forward slashes |
| `platform_asset_path(root, relative)` | Normalized asset path under `root` |
| `platform_home()` | `HOME`, or `USERPROFILE` as a fallback |
| `platform_data_dir()` | Writable per-user data directory, possibly empty |
| `platform_save_path(app, file)` | Flat `<data dir>/<app>-<file>` save path |
| `platform_data_file(file)` | Single-file path inside `platform_data_dir()` |

`platform_save_path` deliberately uses a filename prefix instead of a
subdirectory: N++ file I/O does not create directories, so a flat path works
on every host without extra setup. When no writable data directory can be
detected, both helpers fall back to a relative filename.

Forward-slash asset paths are accepted by the N++ graphics runtime on all
supported hosts, so `platform_asset_path` is the safest way to build paths
from a shared asset list.
