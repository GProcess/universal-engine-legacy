execute_process(COMMAND "${CLI}" local system info RESULT_VARIABLE code
                OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NATIVE)
    # Match the complete-read prerequisite of system_native_integration. Keep host data private.
    if(NOT code STREQUAL "0" OR NOT error STREQUAL "" OR NOT output MATCHES "Status: complete\n$")
        message(FATAL_ERROR "Expected a complete local report, exit ${code}")
    endif()
    foreach(field IN ITEMS "Operating system" "OS version" "Native architecture" "CPU model"
                           "Online logical processors" "Physical cores" "Total physical memory"
                           "Available physical memory" "Uptime" "Hostname")
        if(NOT output MATCHES "(^|\n)${field}: [^\n]+\n")
            message(FATAL_ERROR "Missing local report field ${field}")
        endif()
    endforeach()
elseif(NOT code STREQUAL "1" OR NOT output STREQUAL "" OR
       NOT error STREQUAL "Local system information failed (unsupported).\n")
    message(FATAL_ERROR "Expected unsupported local report, exit ${code}")
endif()
