# `std.crypto`

The `stdlib/crypto.npp` module exposes `hash_sha256(text: string) -> string` and `hmac_sha256(key: string, message: string) -> string`. Both return 64-character lowercase hexadecimal digests. The implementation is written in pure N++ (`crypto_sha256`) using integer and string builtins, so it works on the LLVM path and on the builtin x86-64 native backend. Direct `sha256(...)` builtin calls are lowered to `crypto_sha256` when the native backend is selected.

## Example

```npp
import std.crypto

fn main() {
    let digest = hash_sha256("N++")
    print(digest)

    let signature = hmac_sha256("shared secret", "request body")
    print(signature)
}
```

Both functions process the UTF-8 bytes of N++ strings. HMAC-SHA-256 is implemented in pure N++ using an internal hexadecimal byte representation, so the pads and zero bytes are handled without placing binary data in a NUL-terminated string. The implementation is covered by RFC 4231 test vectors, including a key longer than the 64-byte SHA-256 block.

The module does not expose streaming hashing, AES or other encryption, general signature verification, cryptographically secure random numbers or password hashing.

**Security note:** SHA-256 is a general-purpose digest, not a password-storage algorithm. Do not store passwords as a plain SHA-256 digest; use a dedicated password-hashing algorithm such as Argon2id or scrypt in a suitable maintained library.
