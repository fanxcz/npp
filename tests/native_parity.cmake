# Audit every stdlib module against both backends.
# Each module is imported by a minimal program. The report goes to the build tree.
if(NOT DEFINED NPP_BIN OR NOT DEFINED NPP_SOURCE_DIR OR NOT DEFINED PARITY_DIR)
  message(FATAL_ERROR "NPP_BIN, NPP_SOURCE_DIR and PARITY_DIR are required")
endif()

set(SCRATCH "${PARITY_DIR}")
file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

file(GLOB MODULES "${NPP_SOURCE_DIR}/stdlib/*.npp")
list(SORT MODULES)

set(NATIVE_OK "")
set(NATIVE_NO "")
set(LLVM_OK "")
foreach(module ${MODULES})
  get_filename_component(name "${module}" NAME_WE)
  set(source "${SCRATCH}/${name}.npp")
  file(WRITE "${source}" "import std.${name}\nfn main() { }\n")

  execute_process(
    COMMAND "${NPP_BIN}" check "${source}" --backend native
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(rc EQUAL 0)
    list(APPEND NATIVE_OK "${name}")
  else()
    list(APPEND NATIVE_NO "${name}")
    string(STRIP "${out}\n${err}" detail)
    set("DETAIL_${name}" "${detail}")
  endif()

  execute_process(
    COMMAND "${NPP_BIN}" check "${source}" --backend llvm
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(rc EQUAL 0)
    list(APPEND LLVM_OK "${name}")
  else()
    message(FATAL_ERROR "std.${name} failed LLVM check:\n${out}\n${err}")
  endif()
endforeach()

string(REPLACE ";" "\n" native_ok_text "${NATIVE_OK}")
string(REPLACE ";" "\n" native_no_text "${NATIVE_NO}")
set(report "${PARITY_DIR}/stdlib-parity-report.txt")
file(WRITE "${report}"
  "N++ stdlib backend parity\n\n"
  "[native]\n${native_ok_text}\n\n"
  "[LLVM-only]\n${native_no_text}\n")

# These modules are pure N++ or native builtin wrappers and must never regress.
# std.math is LLVM-only: it wraps the full libm-style builtin set (erf, tgamma,
# lgamma, ...) which the freestanding native backend deliberately does not
# reimplement. vec2/vec3 import std.math, so they are LLVM-only as well.
set(EXPECTED base64 collections crypto datetime deque env fs io json map
             memory option os random result set string sys text time uuid)
foreach(name ${EXPECTED})
  if(NOT "${name}" IN_LIST NATIVE_OK)
    message(FATAL_ERROR
      "Expected std.${name} to work on the native backend. Diagnostic:\n${DETAIL_${name}}\nReport: ${report}")
  endif()
endforeach()

message(STATUS "Stdlib parity: ${report}")
message(STATUS "  native: ${NATIVE_OK}")
message(STATUS "  LLVM-only: ${NATIVE_NO}")
