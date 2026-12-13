# std.compress

Optional zlib compression and decompression for UTF-8 text.

| Function | Description |
|---|---|
| compress_available() | Checks whether a compatible zlib shared library is available |
| compress_zlib_text(text, level) | Compresses UTF-8 text and returns lowercase hexadecimal data |
| decompress_zlib_text(hex, max_output_bytes) | Decompresses UTF-8 text; returns an empty string on failure |
| decompress_zlib_text_checked(hex, max_output_bytes, out) | Checked decompression; returns false on invalid data or size-limit failure |
| compress_gzip_available() | Checks GZIP support in the runtime zlib library |
| compress_gzip_text(text, level) | Compresses UTF-8 text as a GZIP stream and returns lowercase hex |
| decompress_gzip_text(hex, max_output_bytes) | Decompresses GZIP text; returns an empty string on failure |
| decompress_gzip_text_checked(hex, max_output_bytes, out) | Checked GZIP decompression with an output limit |

Compression levels follow zlib conventions: `-1` for the default and `0..9`
for no compression through best compression. Decompression requires an explicit
output limit between 1 byte and 16 MiB.

Example:

```npp
import std.compress

fn main() {
    if !compress_available() {
        print("zlib is not installed")
        return
    }

    let compressed = compress_zlib_text("Hello, N++", 6)
    let mut restored = ""
    if decompress_zlib_text_checked(compressed, 1024, &restored) {
        print(restored)
    }
}
```

This implementation provides **zlib-wrapped DEFLATE** and **GZIP** streams. It does not create ZIP archives or `.zip` containers.
Compressed binary bytes are represented as hex so they are safe to store in
N++ strings. The source and restored value must be valid UTF-8 text without
embedded NUL bytes. It is an LLVM-runtime API and requires a compatible
`zlib` shared library at runtime; it is not supported by the built-in native
x86-64 backend. Input is limited to 16 MiB and checked decompression is capped
at 16 MiB to bound memory use.

For GZIP, call `compress_gzip_available()` before using
`compress_gzip_text` / `decompress_gzip_text_checked`. GZIP uses a separate
wrapper header and trailer; it is not the same byte stream as zlib-wrapped
DEFLATE.
