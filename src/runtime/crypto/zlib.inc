// Optional zlib runtime loaded dynamically; no build-time zlib headers or
// link dependency are required. The public N++ wrapper transports compressed
// bytes as lowercase hexadecimal because N++ strings are UTF-8 C strings.

struct NppZStream {
    unsigned char* next_in = nullptr;
    unsigned int avail_in = 0;
    unsigned long total_in = 0;
    unsigned char* next_out = nullptr;
    unsigned int avail_out = 0;
    unsigned long total_out = 0;
    char* msg = nullptr;
    void* state = nullptr;
    void* zalloc = nullptr;
    void* zfree = nullptr;
    void* opaque = nullptr;
    int data_type = 0;
    unsigned long adler = 0;
    unsigned long reserved = 0;
};

struct NppZlibApi {
    using CompressBound = unsigned long (*)(unsigned long);
    using Compress2 = int (*)(unsigned char*, unsigned long*,
                               const unsigned char*, unsigned long, int);
    using Uncompress = int (*)(unsigned char*, unsigned long*,
                               const unsigned char*, unsigned long);
    using Version = const char* (*)();
    using DeflateInit2 = int (*)(NppZStream*, int, int, int, int, int, const char*, int);
    using Deflate = int (*)(NppZStream*, int);
    using DeflateEnd = int (*)(NppZStream*);
    using InflateInit2 = int (*)(NppZStream*, int, const char*, int);
    using Inflate = int (*)(NppZStream*, int);
    using InflateEnd = int (*)(NppZStream*);

    void* handle = nullptr;
    CompressBound compressBound = nullptr;
    Compress2 compress2 = nullptr;
    Uncompress uncompress = nullptr;
    Version version = nullptr;
    DeflateInit2 deflateInit2 = nullptr;
    Deflate deflate = nullptr;
    DeflateEnd deflateEnd = nullptr;
    InflateInit2 inflateInit2 = nullptr;
    Inflate inflate = nullptr;
    InflateEnd inflateEnd = nullptr;
};

static NppZlibApi gNppZlib;

static bool npp_load_zlib_runtime() {
    if (gNppZlib.compressBound && gNppZlib.compress2 && gNppZlib.uncompress)
        return true;

#if defined(_WIN32)
    const char* candidates[] = {"zlib1.dll", "zlib.dll"};
    HMODULE module = nullptr;
    for (const char* name : candidates) {
        module = LoadLibraryA(name);
        if (module)
            break;
    }
    if (!module)
        return false;
    gNppZlib.handle = module;
    gNppZlib.compressBound = reinterpret_cast<NppZlibApi::CompressBound>(
        GetProcAddress(module, "compressBound"));
    gNppZlib.compress2 = reinterpret_cast<NppZlibApi::Compress2>(
        GetProcAddress(module, "compress2"));
    gNppZlib.uncompress = reinterpret_cast<NppZlibApi::Uncompress>(
        GetProcAddress(module, "uncompress"));
    gNppZlib.version = reinterpret_cast<NppZlibApi::Version>(
        GetProcAddress(module, "zlibVersion"));
    gNppZlib.deflateInit2 = reinterpret_cast<NppZlibApi::DeflateInit2>(
        GetProcAddress(module, "deflateInit2_"));
    gNppZlib.deflate =
        reinterpret_cast<NppZlibApi::Deflate>(GetProcAddress(module, "deflate"));
    gNppZlib.deflateEnd =
        reinterpret_cast<NppZlibApi::DeflateEnd>(GetProcAddress(module, "deflateEnd"));
    gNppZlib.inflateInit2 = reinterpret_cast<NppZlibApi::InflateInit2>(
        GetProcAddress(module, "inflateInit2_"));
    gNppZlib.inflate =
        reinterpret_cast<NppZlibApi::Inflate>(GetProcAddress(module, "inflate"));
    gNppZlib.inflateEnd =
        reinterpret_cast<NppZlibApi::InflateEnd>(GetProcAddress(module, "inflateEnd"));
#elif defined(__APPLE__)
    const char* candidates[] = {"libz.1.dylib", "libz.dylib",
                                "/usr/lib/libz.1.dylib"};
    void* module = nullptr;
    for (const char* name : candidates) {
        module = dlopen(name, RTLD_LAZY | RTLD_LOCAL);
        if (module)
            break;
    }
    if (!module)
        return false;
    gNppZlib.handle = module;
    gNppZlib.compressBound =
        reinterpret_cast<NppZlibApi::CompressBound>(dlsym(module, "compressBound"));
    gNppZlib.compress2 =
        reinterpret_cast<NppZlibApi::Compress2>(dlsym(module, "compress2"));
    gNppZlib.uncompress =
        reinterpret_cast<NppZlibApi::Uncompress>(dlsym(module, "uncompress"));
    gNppZlib.version =
        reinterpret_cast<NppZlibApi::Version>(dlsym(module, "zlibVersion"));
    gNppZlib.deflateInit2 =
        reinterpret_cast<NppZlibApi::DeflateInit2>(dlsym(module, "deflateInit2_"));
    gNppZlib.deflate =
        reinterpret_cast<NppZlibApi::Deflate>(dlsym(module, "deflate"));
    gNppZlib.deflateEnd =
        reinterpret_cast<NppZlibApi::DeflateEnd>(dlsym(module, "deflateEnd"));
    gNppZlib.inflateInit2 =
        reinterpret_cast<NppZlibApi::InflateInit2>(dlsym(module, "inflateInit2_"));
    gNppZlib.inflate =
        reinterpret_cast<NppZlibApi::Inflate>(dlsym(module, "inflate"));
    gNppZlib.inflateEnd =
        reinterpret_cast<NppZlibApi::InflateEnd>(dlsym(module, "inflateEnd"));
#else
    const char* candidates[] = {"libz.so.1", "libz.so"};
    void* module = nullptr;
    for (const char* name : candidates) {
        module = dlopen(name, RTLD_LAZY | RTLD_LOCAL);
        if (module)
            break;
    }
    if (!module)
        return false;
    gNppZlib.handle = module;
    gNppZlib.compressBound =
        reinterpret_cast<NppZlibApi::CompressBound>(dlsym(module, "compressBound"));
    gNppZlib.compress2 =
        reinterpret_cast<NppZlibApi::Compress2>(dlsym(module, "compress2"));
    gNppZlib.uncompress =
        reinterpret_cast<NppZlibApi::Uncompress>(dlsym(module, "uncompress"));
    gNppZlib.version =
        reinterpret_cast<NppZlibApi::Version>(dlsym(module, "zlibVersion"));
    gNppZlib.deflateInit2 =
        reinterpret_cast<NppZlibApi::DeflateInit2>(dlsym(module, "deflateInit2_"));
    gNppZlib.deflate =
        reinterpret_cast<NppZlibApi::Deflate>(dlsym(module, "deflate"));
    gNppZlib.deflateEnd =
        reinterpret_cast<NppZlibApi::DeflateEnd>(dlsym(module, "deflateEnd"));
    gNppZlib.inflateInit2 =
        reinterpret_cast<NppZlibApi::InflateInit2>(dlsym(module, "inflateInit2_"));
    gNppZlib.inflate =
        reinterpret_cast<NppZlibApi::Inflate>(dlsym(module, "inflate"));
    gNppZlib.inflateEnd =
        reinterpret_cast<NppZlibApi::InflateEnd>(dlsym(module, "inflateEnd"));
#endif

    return gNppZlib.compressBound && gNppZlib.compress2 && gNppZlib.uncompress;
}

static int npp_zlib_hex_value(unsigned char ch) {
    if (ch >= '0' && ch <= '9')
        return ch - '0';
    if (ch >= 'a' && ch <= 'f')
        return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F')
        return ch - 'A' + 10;
    return -1;
}

bool npp_zlib_available() {
    return npp_load_zlib_runtime();
}

// Compresses UTF-8 text with the zlib wrapper and returns lowercase hex.
// Supported levels: -1 (zlib default), or 0..9. Empty string means failure.
char* npp_zlib_compress_hex(const char* text, int64_t level) {
    if (!text || level < -1 || level > 9 || !npp_load_zlib_runtime())
        return nx_strdup("");

    const size_t input_size = std::strlen(text);
    constexpr size_t kMaxInput = 16u * 1024u * 1024u;
    if (input_size > kMaxInput ||
        !npp_string_valid_utf8(text) ||
        input_size > static_cast<size_t>(std::numeric_limits<unsigned long>::max()))
        return nx_strdup("");

    const unsigned long source_size = static_cast<unsigned long>(input_size);
    const unsigned long bound = gNppZlib.compressBound(source_size);
    if (bound > static_cast<unsigned long>(kMaxInput * 2u))
        return nx_strdup("");

    std::vector<unsigned char> compressed(static_cast<size_t>(bound));
    unsigned long compressed_size = bound;
    const int result = gNppZlib.compress2(
        compressed.data(), &compressed_size,
        reinterpret_cast<const unsigned char*>(text),
        source_size, static_cast<int>(level));
    if (result != 0)
        return nx_strdup("");

    static constexpr char kHex[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(static_cast<size_t>(compressed_size) * 2u);
    for (unsigned long i = 0; i < compressed_size; ++i) {
        const unsigned char value = compressed[static_cast<size_t>(i)];
        hex.push_back(kHex[value >> 4]);
        hex.push_back(kHex[value & 15]);
    }
    return nx_strdup(hex.c_str());
}

// Checked decompression for UTF-8 text. max_output must be 1..16 MiB.
// Binary payloads and embedded NUL are rejected because N++ strings cannot
// represent arbitrary byte buffers.
bool npp_zlib_decompress_hex_checked(const char* encoded,
                                     int64_t max_output,
                                     char** out) {
    if (!out)
        return false;
    *out = nullptr;
    if (!encoded || max_output <= 0 || max_output > 16 * 1024 * 1024 ||
        !npp_load_zlib_runtime())
        return false;

    const size_t encoded_size = std::strlen(encoded);
    if (encoded_size == 0 || (encoded_size & 1u) != 0 ||
        encoded_size > 32u * 1024u * 1024u)
        return false;

    std::vector<unsigned char> compressed(encoded_size / 2u);
    for (size_t i = 0; i < compressed.size(); ++i) {
        const int hi = npp_zlib_hex_value(static_cast<unsigned char>(encoded[i * 2u]));
        const int lo = npp_zlib_hex_value(static_cast<unsigned char>(encoded[i * 2u + 1u]));
        if (hi < 0 || lo < 0)
            return false;
        compressed[i] = static_cast<unsigned char>((hi << 4) | lo);
    }

    std::vector<unsigned char> plain(static_cast<size_t>(max_output) + 1u, 0);
    unsigned long plain_size = static_cast<unsigned long>(max_output);
    const int result = gNppZlib.uncompress(
        plain.data(), &plain_size, compressed.data(),
        static_cast<unsigned long>(compressed.size()));
    if (result != 0 || plain_size > static_cast<unsigned long>(max_output))
        return false;

    plain[static_cast<size_t>(plain_size)] = 0;
    if (std::memchr(plain.data(), 0, static_cast<size_t>(plain_size)) != nullptr)
        return false;
    const char* text = reinterpret_cast<const char*>(plain.data());
    if (!npp_string_valid_utf8(text))
        return false;

    char* copy = static_cast<char*>(nx_managed_alloc(static_cast<size_t>(plain_size) + 1u));
    if (!copy)
        return false;
    std::memcpy(copy, plain.data(), static_cast<size_t>(plain_size));
    copy[plain_size] = 0;
    *out = copy;
    return true;
}

char* npp_zlib_decompress_hex(const char* encoded, int64_t max_output) {
    char* out = nullptr;
    if (!npp_zlib_decompress_hex_checked(encoded, max_output, &out))
        return nx_strdup("");
    return out;
}


bool npp_gzip_available() {
    return npp_load_zlib_runtime() && gNppZlib.version && gNppZlib.deflateInit2 &&
           gNppZlib.deflate && gNppZlib.deflateEnd && gNppZlib.inflateInit2 &&
           gNppZlib.inflate && gNppZlib.inflateEnd;
}

static char* npp_hex_encode_compressed(const unsigned char* bytes, size_t length) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(length * 2u);
    for (size_t i = 0; i < length; ++i) {
        const unsigned char value = bytes[i];
        hex.push_back(kHex[value >> 4]);
        hex.push_back(kHex[value & 15]);
    }
    return nx_strdup(hex.c_str());
}

static bool npp_hex_decode_compressed(const char* encoded,
                                      std::vector<unsigned char>& output) {
    if (!encoded)
        return false;
    const size_t encoded_size = std::strlen(encoded);
    if (encoded_size == 0 || (encoded_size & 1u) != 0 ||
        encoded_size > 32u * 1024u * 1024u)
        return false;
    output.resize(encoded_size / 2u);
    for (size_t i = 0; i < output.size(); ++i) {
        const int hi = npp_zlib_hex_value(static_cast<unsigned char>(encoded[i * 2u]));
        const int lo = npp_zlib_hex_value(static_cast<unsigned char>(encoded[i * 2u + 1u]));
        if (hi < 0 || lo < 0)
            return false;
        output[i] = static_cast<unsigned char>((hi << 4) | lo);
    }
    return true;
}

static char* npp_zlib_checked_text_copy(const unsigned char* bytes, size_t length) {
    if (std::memchr(bytes, 0, length) != nullptr)
        return nullptr;
    std::vector<unsigned char> terminated(bytes, bytes + length);
    terminated.push_back(0);
    const char* text = reinterpret_cast<const char*>(terminated.data());
    if (!npp_string_valid_utf8(text))
        return nullptr;
    char* copy = static_cast<char*>(nx_managed_alloc(length + 1u));
    if (!copy)
        return nullptr;
    if (length)
        std::memcpy(copy, bytes, length);
    copy[length] = 0;
    return copy;
}

// GZIP is a different wrapper around DEFLATE (windowBits 15+16).
// Like zlib text compression, the transport is hexadecimal rather than binary.
char* npp_gzip_compress_hex(const char* text, int64_t level) {
    if (!text || level < -1 || level > 9 || !npp_gzip_available() ||
        !npp_string_valid_utf8(text))
        return nx_strdup("");

    const size_t input_size = std::strlen(text);
    constexpr size_t kMaxInput = 16u * 1024u * 1024u;
    if (input_size > kMaxInput ||
        input_size > static_cast<size_t>(std::numeric_limits<unsigned int>::max()))
        return nx_strdup("");

    const unsigned long bound = gNppZlib.compressBound(static_cast<unsigned long>(input_size));
    if (bound > static_cast<unsigned long>(kMaxInput * 2u))
        return nx_strdup("");

    std::vector<unsigned char> compressed(static_cast<size_t>(bound) + 64u);
    NppZStream stream;
    const int init_result = gNppZlib.deflateInit2(
        &stream, static_cast<int>(level), 8, 31, 8, 0,
        gNppZlib.version(), static_cast<int>(sizeof(NppZStream)));
    if (init_result != 0)
        return nx_strdup("");

    stream.next_in = reinterpret_cast<unsigned char*>(const_cast<char*>(text));
    stream.avail_in = static_cast<unsigned int>(input_size);
    stream.next_out = compressed.data();
    stream.avail_out = static_cast<unsigned int>(compressed.size());
    const int result = gNppZlib.deflate(&stream, 4);
    const unsigned long output_size = stream.total_out;
    gNppZlib.deflateEnd(&stream);
    if (result != 1 || output_size > compressed.size())
        return nx_strdup("");
    return npp_hex_encode_compressed(compressed.data(), static_cast<size_t>(output_size));
}

bool npp_gzip_decompress_hex_checked(const char* encoded,
                                     int64_t max_output,
                                     char** out) {
    if (!out)
        return false;
    *out = nullptr;
    if (max_output <= 0 || max_output > 16 * 1024 * 1024 ||
        !npp_gzip_available())
        return false;

    std::vector<unsigned char> compressed;
    if (!npp_hex_decode_compressed(encoded, compressed))
        return false;
    if (compressed.size() > static_cast<size_t>(std::numeric_limits<unsigned int>::max()))
        return false;

    std::vector<unsigned char> plain(static_cast<size_t>(max_output) + 1u, 0);
    NppZStream stream;
    const int init_result = gNppZlib.inflateInit2(
        &stream, 31, gNppZlib.version(), static_cast<int>(sizeof(NppZStream)));
    if (init_result != 0)
        return false;

    stream.next_in = compressed.data();
    stream.avail_in = static_cast<unsigned int>(compressed.size());
    stream.next_out = plain.data();
    stream.avail_out = static_cast<unsigned int>(max_output);
    const int result = gNppZlib.inflate(&stream, 4);
    const unsigned long output_size = stream.total_out;
    const unsigned int remaining_input = stream.avail_in;
    gNppZlib.inflateEnd(&stream);
    if (result != 1 || remaining_input != 0 ||
        output_size > static_cast<unsigned long>(max_output))
        return false;

    plain[static_cast<size_t>(output_size)] = 0;
    char* copy = npp_zlib_checked_text_copy(plain.data(), static_cast<size_t>(output_size));
    if (!copy)
        return false;
    *out = copy;
    return true;
}

char* npp_gzip_decompress_hex(const char* encoded, int64_t max_output) {
    char* out = nullptr;
    if (!npp_gzip_decompress_hex_checked(encoded, max_output, &out))
        return nx_strdup("");
    return out;
}
