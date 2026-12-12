# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# K97: real compiled 3.10-3.13 fixtures: loop latch joins and `while True:` suites under try, implicit exits
# before a terminal try, returns from a for loop inside a try, await-throw stubs in coroutines, one-fact near
# misses (compile only).
set(_k97_seen "")
foreach(_k97_python IN LISTS XXDECOMPILER_PYTHON_INTERPRETERS)
    execute_process(COMMAND "${_k97_python}" -I -B -c "import sys; print('%d%d' % sys.version_info[:2])"
        OUTPUT_VARIABLE _k97_tag OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(_k97_tag MATCHES "^(310|311|312|313)$" AND NOT _k97_tag IN_LIST _k97_seen)
        list(APPEND _k97_seen "${_k97_tag}")
        add_test(NAME xxdecompiler_python_k97_${_k97_tag}
            COMMAND "${_k97_python}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/test_k97.py"
            --driver "$<TARGET_FILE:xxdecompiler_python_source_driver>"
            --work "${CMAKE_CURRENT_BINARY_DIR}/k97-${_k97_tag}")
        set_tests_properties(xxdecompiler_python_k97_${_k97_tag}
            PROPERTIES TIMEOUT 600 LABELS "python;compile-only;proof")
    endif()
endforeach()
