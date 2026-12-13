# std.toml

A pure-N++ reader for a deliberately limited TOML configuration subset.

| Function | Description |
|---|---|
| toml_get_raw(source, key) | Root-level value text |
| toml_get(source, key) | Root-level scalar with outer quotes removed |
| toml_get_section(source, section, key) | Scalar inside one [section] |
| toml_has(source, key) | Checks whether a root-level key is present |
| toml_has_section(source, section, key) | Checks a section key |
| toml_get_bool(source, key, fallback) | Reads true/false |
| toml_get_i64(source, key, fallback) | Reads a signed decimal integer |
| toml_get_section_bool(source, section, key, fallback) | Reads a boolean in a section |
| toml_get_section_i64(source, section, key, fallback) | Reads a signed decimal integer in a section |
| toml_value_type(source, key) | Reports string, boolean, array, inline_table, float, integer_or_other or missing |

Example:

```npp
import std.toml

fn main() {
    let config = "name = \"N++\"\nport = 8080\n[server]\nhost = \"localhost\""
    print(toml_get(config, "name"))
    print(str_i64(toml_get_i64(config, "port", 3000)))
    print(toml_get_section(config, "server", "host"))
}
```

Only unquoted ASCII keys, one-level section headers, comments outside
double-quoted strings, basic quoted strings, booleans, decimal integers and
simple decimal floats are recognized. Arrays and inline tables are returned as
raw text but are not decoded. Multiline strings, dates, numeric separators,
escaped keys and the complete TOML grammar are not implemented.
