# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
target_sources(xxdecompiler PRIVATE
    src/xxdecompiler_python_py27_print.h
    src/xxdecompiler_python_py27_print.c
    src/xxdecompiler_python_py27_print_statements.c
    src/xxdecompiler_python_py27_leftovers.inc
    src/xxdecompiler_python_py27_folds.inc
    src/xxdecompiler_python_py27_assignment.inc
    src/xxdecompiler_python_py27_spelling.inc
    src/xxdecompiler_python_py27_continue.inc
    src/xxdecompiler_python_py27_stack.inc
    src/xxdecompiler_python_py27_history55.inc
    src/xxdecompiler_python_py27_suite55.inc
    src/xxdecompiler_python_py27_filter55.inc)
target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_py27_layout62.inc)
target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_py27_joins62.inc)
target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_py27_real62.inc)
target_sources(xxdecompiler PRIVATE src/xxdecompiler_python_py27_else_continue73.inc)
set(XXDECOMPILER_PYTHON27 "" CACHE FILEPATH "Optional CPython 2.7 interpreter for compile-only printer/oracle gates")
set(XXDECOMPILER_PYTHON_COMPARE_INTERPRETERS "" CACHE STRING "Additional CPython 3.6-3.13 comparator interpreters (;-list)")
set(XXDECOMPILER_PY27_CONSOLE "" CACHE FILEPATH "Built CXDecompiler executable for optional 2.7 console gates")
set(XXDECOMPILER_PY27_CORPUS "" CACHE PATH "Prepared Python 2.7 input-only private corpus")
