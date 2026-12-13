# std.log

Console-only logging helpers.

| Function | Description |
|---|---|
| log_format(level, message) | Returns a formatted [LEVEL] message |
| log_write(level, message) | Prints an arbitrary level |
| log_debug(message) | Prints DEBUG |
| log_info(message) | Prints INFO |
| log_warn(message) | Prints WARN |
| log_error(message) | Prints ERROR |

Example:

```npp
import std.log

fn main() {
    log_info("server started")
    log_warn("configuration uses defaults")
    log_error("request failed")
}
```

This first implementation writes to stdout and does not provide a file sink,
timestamps, global severity filtering or structured fields. File logging will
be added only with append-safe runtime I/O.
