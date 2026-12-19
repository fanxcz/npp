if(NOT DEFINED NPP_BIN OR NOT DEFINED TEST_BINARY_DIR OR NOT DEFINED TEST_NATIVE_BACKEND)
  message(FATAL_ERROR "NPP_BIN, TEST_BINARY_DIR, and TEST_NATIVE_BACKEND are required")
endif()

set(TEST_DIR "${TEST_BINARY_DIR}/division-zero-smoke")
file(REMOVE_RECURSE "${TEST_DIR}")
file(MAKE_DIRECTORY "${TEST_DIR}")

if(WIN32)
  set(EXE_SUFFIX ".exe")
else()
  set(EXE_SUFFIX "")
endif()

set(BACKENDS llvm)
if(TEST_NATIVE_BACKEND)
  list(PREPEND BACKENDS native)
endif()

foreach(operation IN ITEMS divide remainder)
  if(operation STREQUAL "divide")
    set(expression "10 / denominator()")
  else()
    set(expression "10 % denominator()")
  endif()

  set(source "${TEST_DIR}/${operation}.npp")
  file(WRITE "${source}"
    "fn denominator() -> i64 { return 0 }\nfn main() { print(${expression}) }\n")

  foreach(backend IN LISTS BACKENDS)
    set(executable "${TEST_DIR}/${operation}-${backend}${EXE_SUFFIX}")
    execute_process(
      COMMAND "${NPP_BIN}" build "${source}" -o "${executable}" --backend "${backend}"
      RESULT_VARIABLE build_rc
      OUTPUT_VARIABLE build_out
      ERROR_VARIABLE build_err)
    if(NOT build_rc EQUAL 0)
      message(FATAL_ERROR
        "Could not compile dynamic ${operation} test using ${backend}:\n${build_out}\n${build_err}")
    endif()

    execute_process(
      COMMAND "${executable}"
      RESULT_VARIABLE run_rc
      OUTPUT_VARIABLE run_out
      ERROR_VARIABLE run_err)
    set(combined "${run_out}\n${run_err}")
    if(run_rc EQUAL 0 OR NOT combined MATCHES "N\\+\\+ runtime error: division by zero")
      message(FATAL_ERROR
        "Expected a clean division-by-zero diagnostic using ${backend} for ${operation}; exit=${run_rc}\n${combined}")
    endif()
  endforeach()
endforeach()

# Signed division and remainder have one additional unrepresentable case:
# INT64_MIN / -1. Both backends must report it instead of producing LLVM poison
# or taking the x86 #DE exception.
foreach(operation IN ITEMS divide remainder)
  if(operation STREQUAL "divide")
    set(expression "minimum() / negative_one()")
  else()
    set(expression "minimum() % negative_one()")
  endif()

  set(source "${TEST_DIR}/${operation}-overflow.npp")
  file(WRITE "${source}"
    "fn minimum() -> i64 { return -9223372036854775808 }\n"
    "fn negative_one() -> i64 { return -1 }\n"
    "fn main() { print(${expression}) }\n")

  foreach(backend IN LISTS BACKENDS)
    set(executable "${TEST_DIR}/${operation}-overflow-${backend}${EXE_SUFFIX}")
    execute_process(
      COMMAND "${NPP_BIN}" build "${source}" -o "${executable}" --backend "${backend}"
      RESULT_VARIABLE build_rc
      OUTPUT_VARIABLE build_out
      ERROR_VARIABLE build_err)
    if(NOT build_rc EQUAL 0)
      message(FATAL_ERROR
        "Could not compile ${operation} overflow test using ${backend}:\n${build_out}\n${build_err}")
    endif()

    execute_process(
      COMMAND "${executable}"
      RESULT_VARIABLE run_rc
      OUTPUT_VARIABLE run_out
      ERROR_VARIABLE run_err)
    set(combined "${run_out}\n${run_err}")
    if(run_rc EQUAL 0 OR NOT combined MATCHES "N\\+\\+ runtime error: signed integer division overflow")
      message(FATAL_ERROR
        "Expected a clean signed integer overflow diagnostic using ${backend} for ${operation}; exit=${run_rc}\n${combined}")
    endif()
  endforeach()
endforeach()

file(REMOVE_RECURSE "${TEST_DIR}")
message(STATUS "N++ dynamic division checks: PASS")

# Narrow signed values must be checked before widening for the host divide.
file(MAKE_DIRECTORY "${TEST_DIR}")
set(source "${TEST_DIR}/narrow-overflow.npp")
file(WRITE "${source}" "fn divide(x: i8, y: i8) -> i8 { return x / y }\nfn main() { print(divide(-128, -1)) }\n")
foreach(mode IN ITEMS --vm --interp=tree)
  execute_process(COMMAND "${NPP_BIN}" run "${source}" "${mode}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(rc EQUAL 0 OR NOT "${out}${err}" MATCHES "signed integer division overflow")
    message(FATAL_ERROR "${mode} narrow division overflow: ${out}${err}")
  endif()
endforeach()
foreach(backend IN LISTS BACKENDS)
  set(exe "${TEST_DIR}/narrow-${backend}${EXE_SUFFIX}")
  execute_process(COMMAND "${NPP_BIN}" build "${source}" -o "${exe}" --backend "${backend}" COMMAND_ERROR_IS_FATAL ANY)
  execute_process(COMMAND "${exe}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(rc EQUAL 0 OR NOT "${out}${err}" MATCHES "signed integer division overflow")
    message(FATAL_ERROR "${backend} narrow division overflow: ${out}${err}")
  endif()
endforeach()
# Indexing a slice must respect its logical length as well as the backing array.
file(WRITE "${source}" "fn get(i: i64) -> i64 { let values = [1, 2, 3]\n let view = values[0..1]\n return view[i] }\nfn main() { print(get(1)) }\n")
foreach(mode IN ITEMS --vm --interp=tree)
  execute_process(COMMAND "${NPP_BIN}" run "${source}" "${mode}"
    RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(rc EQUAL 0 OR NOT "${out}${err}" MATCHES "NX5002")
    message(FATAL_ERROR "${mode} missing slice bounds diagnostic: ${out}${err}")
  endif()
endforeach()
file(REMOVE_RECURSE "${TEST_DIR}")
