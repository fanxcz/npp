
// Existing runtime API -------------------------------------------------------
static char* nx_strdup(const char* src) {
    if (!src)
        src = "";
    size_t n = std::strlen(src);
    char* out = (char*)nx_managed_alloc(n + 1);
    if (!out)
        return nullptr;
    std::memcpy(out, src, n + 1);
    return out;
}
double npp_sqrt(double x) {
    return std::sqrt(x);
}
double npp_sin(double x) {
    return std::sin(x);
}
double npp_cos(double x) {
    return std::cos(x);
}
double npp_tan(double x) {
    return std::tan(x);
}
double npp_atan2(double y, double x) {
    return std::atan2(y, x);
}
double npp_floor(double x) {
    return std::floor(x);
}
double npp_ceil(double x) {
    return std::ceil(x);
}
double npp_pow(double base, double exponent) {
    return std::pow(base, exponent);
}

double npp_abs(double x) { return std::fabs(x); }
double npp_cbrt(double x) { return npp_math::cubeRoot(x); }
double npp_exp(double x) { return std::exp(x); }
double npp_exp2(double x) { return std::exp2(x); }
double npp_log(double x) { return std::log(x); }
double npp_log2(double x) { return std::log2(x); }
double npp_log10(double x) { return std::log10(x); }
double npp_asin(double x) { return std::asin(x); }
double npp_acos(double x) { return std::acos(x); }
double npp_atan(double x) { return std::atan(x); }
double npp_sinh(double x) { return std::sinh(x); }
double npp_cosh(double x) { return std::cosh(x); }
double npp_tanh(double x) { return std::tanh(x); }
double npp_asinh(double x) { return std::asinh(x); }
double npp_acosh(double x) { return std::acosh(x); }
double npp_atanh(double x) { return std::atanh(x); }
double npp_trunc(double x) { return std::trunc(x); }
double npp_round(double x) { return std::round(x); }
double npp_erf(double x) { return std::erf(x); }
double npp_erfc(double x) { return std::erfc(x); }
double npp_tgamma(double x) { return std::tgamma(x); }
double npp_lgamma(double x) { return std::lgamma(x); }
double npp_square(double x) { return x * x; }
double npp_cube(double x) { return x * x * x; }
double npp_hypot(double x, double y) { return std::hypot(x, y); }
double npp_fmod(double x, double y) { return std::fmod(x, y); }
double npp_remainder(double x, double y) { return std::remainder(x, y); }
double npp_copysign(double x, double y) { return std::copysign(x, y); }
double npp_nextafter(double x, double y) { return std::nextafter(x, y); }
double npp_fma(double x, double y, double z) { return std::fma(x, y, z); }
bool npp_is_nan(double x) { return std::isnan(x); }
bool npp_is_finite(double x) { return std::isfinite(x); }
bool npp_is_infinite(double x) { return std::isinf(x); }
bool npp_signbit(double x) { return std::signbit(x); }

double npp_to_f64(int64_t x) {
    return double(x);
}
int64_t npp_to_i64(double x) {
    // Define behavior for values outside llround's representable domain.
    // NaN becomes zero; infinities and out-of-range values saturate.
    if (std::isnan(x))
        return 0;
    const double signedLimit = std::ldexp(1.0, 63); // 2^63, exactly representable.
    if (x >= signedLimit)
        return std::numeric_limits<int64_t>::max();
    if (x <= -signedLimit)
        return std::numeric_limits<int64_t>::min();
    // llround preserves the language's existing nearest-integer, halfway-away-from-zero behavior.
    return static_cast<int64_t>(std::llround(x));
}
void npp_print_i64(int64_t x) {
    std::printf("%lld\n", (long long)x);
}
void npp_print_u64(uint64_t x) {
    std::printf("%llu\n", static_cast<unsigned long long>(x));
}
void npp_print_f64(double x) {
    std::printf("%.15g\n", x);
}
void npp_print_bool(bool x) {
    std::puts(x ? "true" : "false");
}
void npp_print_str(const char* x) {
    std::puts(x ? x : "null");
}
