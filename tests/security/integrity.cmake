execute_process(COMMAND "${PROGRAM}" --integrity RESULT_VARIABLE status TIMEOUT 20)
if(NOT "${status}" STREQUAL "77")
    message(FATAL_ERROR "Expected controlled termination, got ${status}")
endif()
