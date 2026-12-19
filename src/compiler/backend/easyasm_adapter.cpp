#include "easyasm_adapter.hpp"

#include <tinyasm.h>

#include <utility>

namespace npp::backend::easyasm {

AssemblyResult assemble(std::string_view source) {
    AssemblyResult result;
    const std::string terminated_source(source);
    tasm_result native_result{};

    if (tasm_api_version() != TASM_API_VERSION) {
        result.error = "EasyASM C API version mismatch";
        return result;
    }

    if (!tasm_assemble(terminated_source.c_str(), &native_result)) {
        result.error_line = native_result.error_line;
        result.error = native_result.error[0] != '\0'
            ? native_result.error
            : "EasyASM assembly failed without a diagnostic";
        tasm_result_free(&native_result);
        return result;
    }

    if (native_result.size != 0) {
        result.bytes.assign(native_result.data,
                            native_result.data + native_result.size);
    }
    tasm_result_free(&native_result);
    return result;
}

} // namespace npp::backend::easyasm
