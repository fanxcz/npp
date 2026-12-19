#include "easyasm_adapter.hpp"

#include <tinyasm.h>

#include <algorithm>
#include <fstream>
#include <utility>

namespace npp::backend::easyasm {

AssemblyResult assemble(std::string_view source) {
    AssemblyResult result;
    const auto nul = source.find('\0');
    if (nul != std::string_view::npos) {
        result.error_line = 1u + static_cast<unsigned>(
            std::count(source.begin(), source.begin() + static_cast<std::string_view::difference_type>(nul), '\n'));
        result.error = "assembly source contains an embedded NUL byte";
        return result;
    }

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

ObjectResult assemble_object(std::string_view source, const std::string& output_path) {
    ObjectResult result;
    const auto nul = source.find('\\0');
    if (nul != std::string_view::npos) {
        result.error_line = 1u + static_cast<unsigned>(
            std::count(source.begin(), source.begin() + static_cast<std::string_view::difference_type>(nul), '\\n'));
        result.error = "assembly source contains an embedded NUL byte";
        return result;
    }

    if (tasm_api_version() != TASM_API_VERSION) {
        result.error = "EasyASM C API version mismatch";
        return result;
    }

    const std::string terminated_source(source);
    tasm_result native_result{};
    if (!tasm_assemble_object(terminated_source.c_str(), &native_result)) {
        result.error_line = native_result.error_line;
        result.error = native_result.error[0] != '\\0'
            ? native_result.error
            : "EasyASM object assembly failed without a diagnostic";
        tasm_result_free(&native_result);
        return result;
    }

    if (!tasm_write_elf64_object(output_path.c_str(), &native_result)) {
        result.error = "EasyASM failed to write ELF64 object: " + output_path;
        tasm_result_free(&native_result);
        return result;
    }
    result.output_path = output_path;
    tasm_result_free(&native_result);
    return result;
}

} // namespace npp::backend::easyasm
