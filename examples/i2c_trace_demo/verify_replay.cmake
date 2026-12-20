execute_process(
    COMMAND "${DEMO}" "${MODE}" "${TRACE_FILE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR "Replay failed for ${TRACE_FILE} (${result})\n${output}\n${error}")
endif()

set(expected "${MODE}: ${EXPECTED_TRANSACTIONS} transactions, ADS1115 AIN0 = ${EXPECTED_COUNTS} counts")
if(NOT output STREQUAL expected)
    message(FATAL_ERROR "Unexpected replay for ${TRACE_FILE}\nExpected: ${expected}\nActual: ${output}")
endif()
