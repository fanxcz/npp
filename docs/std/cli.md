# std.cli

The cli module wraps the process argument array and provides small helpers
for common command-line options.

| Function | Description |
|---|---|
| cli_args_count() | Number of arguments excluding the executable name |
| cli_arg(index, fallback) | Argument at a zero-based index or fallback |
| cli_has_flag(flag) | Exact flag lookup |
| cli_get_option(name, fallback) | Reads both --name value and --name=value |
| cli_parse_i64(value, fallback) | Parses a signed decimal integer |
| cli_get_int_option(name, fallback) | Reads and parses a decimal integer option |
| cli_print_usage(program, usage) | Prints a usage line |
| cli_print_error(message) | Prints an error line |

Example:

```npp
import std.cli

fn main() {
    if cli_has_flag("--help") {
        cli_print_usage("my-tool", "[--output path] [--verbose]")
        return
    }

    let output = cli_get_option("--output", "out.txt")
    let jobs = cli_get_int_option("--jobs", 1)
    print(output)
    print(str_i64(jobs))
}
```

The parser is intentionally small. It does not implement short-option
bundling, option terminators, repeated-option policies or automatic help.
