execute_process(
  COMMAND "${CMAKE_COMMAND}" --build "${BUILD_DIR}" --config "${CONFIG}" --target "compile_fail_${CASE_NAME}"
  RESULT_VARIABLE result
  OUTPUT_VARIABLE output
  ERROR_VARIABLE errors)

if(result EQUAL 0)
  message(FATAL_ERROR "${CASE_NAME}: invalid program compiled successfully")
endif()
if(NOT "${output}\n${errors}" MATCHES "${EXPECTED_DIAGNOSTIC}")
  message(FATAL_ERROR "${CASE_NAME}: compilation failed for an unexpected reason; expected '${EXPECTED_DIAGNOSTIC}':\n${output}\n${errors}")
endif()
