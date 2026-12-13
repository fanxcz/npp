# std.yaml

A pure-N++ reader for flat YAML scalar mappings.

| Function | Description |
|---|---|
| yaml_get_raw(source, key) | Raw root-level scalar text |
| yaml_get(source, key) | Scalar with outer quotes removed |
| yaml_has(source, key) | Checks whether a root-level key exists |
| yaml_get_bool(source, key, fallback) | Reads true/false |
| yaml_get_i64(source, key, fallback) | Reads a signed decimal integer |
| yaml_value_type(source, key) | Reports string, boolean, null, sequence, mapping, float, integer_or_string or missing |
| yaml_is_flat_mapping(source) | Checks the documented flat mapping subset |

Example:

```npp
import std.yaml

fn main() {
    let config = "name: N++\nport: 9000\nenabled: true"
    print(yaml_get(config, "name"))
    print(str_i64(yaml_get_i64(config, "port", 3000)))
    print(str_bool(yaml_get_bool(config, "enabled", false)))
}
```

This is not a general YAML parser. It supports root-level, unindented
key-value lines with scalar values and basic quote-aware comments. Nested
mappings, sequences, anchors, tags, multiline values, flow collections and
full YAML scalar typing are not supported. Use a full YAML implementation
when interoperability with arbitrary YAML documents is required.
