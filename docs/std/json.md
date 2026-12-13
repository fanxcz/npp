# `std.json`

`std.json` is implemented as pure N++ in `stdlib/json.npp`. It uses only string
builtins, so the same module works on the LLVM path and on the builtin x86-64
native backend. The implementation performs bounded, single-pass scans: it
checks balanced delimiters and complete strings, decodes common escapes in
string values, and extracts root-level object properties and array elements.
Direct `json_valid`/`json_get`/`json_type`/`json_array_len`/`json_array_get`
builtin calls are lowered to these helpers when the native backend is selected.

The module is not a fully standards-conformant parser: it does not validate the
complete JSON grammar (number syntax, UTF-8 escapes beyond basic `\uXXXX`,
duplicate keys) and it has no node-count limit. Treat untrusted input with
care and prefer the described bounded scans for configuration-sized documents.

## API

| N++ helper | Result |
|---|---|
| `json_is_valid(json)` | `true` when the input is exactly one valid JSON value (object, array, string, number, boolean or `null`) |
| `json_field(json, key)` | Top-level object property as a decoded string, raw scalar text, or raw JSON object/array |
| `json_value_type(json, key)` | `string`, `number`, `boolean`, `null`, `object`, `array`, `missing` or `invalid` |
| `json_array_length(json, key)` | Length of a top-level array property, or `-1` if input/key/type is invalid |
| `json_array_item(json, key, index)` | Array element as a decoded string, raw scalar text, or raw JSON object/array |

All helpers are also available under the runtime names `json_valid`, `json_get`, `json_type`, `json_array_len` and `json_array_get`.

`json_field` uses a quoted-key search and therefore looks only for root-level
`"key":` spellings; it is not a full tokenizer, so matching text inside a
string value can confuse it. For duplicate property names, the first occurrence
is used. Object/array results preserve the corresponding JSON source text
instead of being re-serialized. A missing property returns an empty string; because a real JSON string may also be empty, call `json_value_type` to distinguish a missing key from an empty-string value.

The module currently does not provide schema validation, typed numeric conversions, object mutation or JSON serialization. Array access is by a root-level property name and integer index; arbitrary JSONPath expressions are not implemented.

## Example

```npp
import std.json

fn main() {
    let data = "{\"theme\":\"dark\",\"version\":1,\"items\":[\"a\",\"b\"]}"
    if !json_is_valid(data) {
        print("Invalid JSON")
        return
    }

    print(json_field(data, "theme"))
    print(json_field(data, "version"))
    print(json_value_type(data, "items"))
    print(json_array_length(data, "items"))
    print(json_array_item(data, "items", 1))
}
```
