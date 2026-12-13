# std.process

The process module provides shell-free process execution using the runtime's
argv parser.

| Function | Description |
|---|---|
| process_run(command_line) | Runs a program without invoking a shell and returns its exit code |
| process_capture(command_line) | Runs a program and returns captured stdout |

Arguments are supplied as one command-line string. Single/double quotes and
backslash escaping are recognized by the runtime. Shell metacharacters are
ordinary argument characters and are not interpreted by a command shell.

Example:

```npp
import std.process

fn main() {
    let status = process_run("git --version")
    print(str_i64(status))
}
```

process_capture is available on the LLVM runtime only. This module is not
supported by the built-in native x86-64 backend. Use it with trusted executable
names and construct quoted arguments carefully.
