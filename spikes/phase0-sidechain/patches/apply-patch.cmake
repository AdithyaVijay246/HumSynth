# THROWAWAY SPIKE. Applies a patch to the fetched JUCE source once; safe to re-run.
# Usage: cmake -DPATCH_FILE=<file> -P apply-patch.cmake   (run with JUCE source as cwd)
execute_process(COMMAND git apply --reverse --check "${PATCH_FILE}"
                RESULT_VARIABLE already_applied OUTPUT_QUIET ERROR_QUIET)
if(already_applied EQUAL 0)
    message(STATUS "Spike patch already applied: ${PATCH_FILE}")
    return()
endif()

execute_process(COMMAND git apply "${PATCH_FILE}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Failed to apply spike patch: ${PATCH_FILE}")
endif()
message(STATUS "Applied spike patch: ${PATCH_FILE}")
