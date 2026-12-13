# std.base64

RFC 4648 Base64 encoding and strict decoding for UTF-8 text.

| Function | Description |
|---|---|
| base64_encode(data) | Encodes the UTF-8 bytes of a string using the standard alphabet and padding |
| base64_decode_checked(data, out) | Strictly decodes canonical Base64 into UTF-8 text; returns false on failure |
| base64_decode(data) | Decodes text, returning an empty string on failure |
| base64_valid(data) | Validates canonical Base64 and the decoded UTF-8 text |

Example:

```npp
import std.base64

fn main() {
    let encoded = base64_encode("Привет")
    print(encoded)

    let mut decoded = ""
    if base64_decode_checked(encoded, &decoded) {
        print(decoded)
    }
}
```

**Important limitation:** N++ strings are NUL-terminated UTF-8 text, not arbitrary
binary buffers. The decoder therefore rejects embedded NUL bytes and decoded
byte sequences that are not valid UTF-8. This module is suitable for encoding
and decoding text, not images, archives, cryptographic keys or arbitrary file
contents. Use a future byte-buffer API for binary data.

The decoder rejects noncanonical padding, invalid characters, truncated
groups, data after padding, invalid UTF-8 and overlong/surrogate UTF-8 forms.
Use `base64_decode_checked` when an empty decoded string must be distinguished
from an invalid input.
