foreach(args IN ITEMS "--invalid" "local" "local;system" "local;system;Info"
                      "remote;system;info" "local;other;info" "local;system;info;--help"
                      "--version;local;system;info")
    execute_process(COMMAND "${CLI}" ${args} RESULT_VARIABLE code
                    OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT code STREQUAL "2" OR NOT output STREQUAL "" OR
       NOT error STREQUAL "Invalid arguments. Use --help.\n")
        message(FATAL_ERROR "Unexpected invalid argument behavior for ${args}, exit ${code}")
    endif()
endforeach()
