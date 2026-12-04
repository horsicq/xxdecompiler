cmake_minimum_required(VERSION 3.20)
foreach(argument IN ITEMS LOADER INPUT SELECTOR COMPILER RUNTIME OUTPUT_DIR)
    if(NOT DEFINED ${argument} OR "${${argument}}" STREQUAL "")
        message(FATAL_ERROR "${argument} is required")
    endif()
endforeach()
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
set(fragment "${OUTPUT_DIR}/describeContents.java")
set(source "${OUTPUT_DIR}/Generated.java")
execute_process(COMMAND "${LOADER}" "${INPUT}" --decompile "${SELECTOR}" --output "${fragment}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "DEX metadata decompilation failed (${status}): ${output}\n${error}")
endif()
string(STRIP "${output}" clean_output)
string(STRIP "${error}" clean_error)
if(NOT clean_output STREQUAL "" OR NOT clean_error STREQUAL "")
    message(FATAL_ERROR "DEX --output mixed diagnostics with successful source generation: ${output}\n${error}")
endif()
if(NOT EXISTS "${fragment}")
    message(FATAL_ERROR "DEX --output did not create the source fragment")
endif()
file(READ "${fragment}" method_source)
if(NOT method_source MATCHES "public int describeContents\\(\\)")
    message(FATAL_ERROR "DEX metadata source lacks the selected describeContents declaration")
endif()
file(WRITE "${source}" "public class Generated {\n${method_source}\n")
file(APPEND "${source}" [=[
    public static void main(String[] args) throws Throwable {
        if (new Generated().describeContents() != 0)
            throw new AssertionError("DEX describeContents round-trip result");
        System.out.println("DEX metadata Java source round-trip passed");
    }
}
]=])
execute_process(COMMAND "${COMPILER}" -encoding UTF-8 -d "${OUTPUT_DIR}" "${source}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "DEX generated Java compilation failed (${status}): ${output}\n${error}")
endif()
execute_process(COMMAND "${RUNTIME}" -cp "${OUTPUT_DIR}" Generated
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error TIMEOUT 30)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "DEX generated Java execution failed (${status}): ${output}\n${error}")
endif()
if(NOT output MATCHES "DEX metadata Java source round-trip passed")
    message(FATAL_ERROR "DEX generated Java omitted its success marker: ${output}\n${error}")
endif()
message(STATUS "${output}")
