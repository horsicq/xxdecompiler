# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source constant/expression/signature is not faithfully representable
...
# CPython 3.10, first line 1; 38 code bytes
# 000000  LOAD_ASSERTION_ERROR
# 000002  POP_TOP
# 000004  LOAD_CONST 0 (<marshal kind 19, count 0>)
# 000006  LOAD_CONST 1 (<lambda>)
# 000008  MAKE_FUNCTION 0
# 000010  STORE_NAME 0 (first)
# 000012  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000014  LOAD_CONST 1 (<lambda>)
# 000016  MAKE_FUNCTION 0
# 000018  STORE_NAME 1 (second)
# 000020  LOAD_BUILD_CLASS
# 000022  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000024  LOAD_CONST 4 (Following)
# 000026  MAKE_FUNCTION 0
# 000028  LOAD_CONST 4 (Following)
# 000030  CALL_FUNCTION 2
# 000032  STORE_NAME 2 (Following)
# 000034  LOAD_CONST 5 (None)
# 000036  RETURN_VALUE
# FALLBACK detached lambda; creation facts unknown
(lambda value: (
# FALLBACK lambda code object 1; creation site unknown; body unavailable
# 
# CPython 3.10, first line 3; 8 code bytes
# 000000  LOAD_CONST 1 (-0)
# 000002  LOAD_FAST 0 (value)
# 000004  BUILD_TUPLE 2
# 000006  RETURN_VALUE
(... if True else ())) )
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
(lambda value: value + 1)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Following:
    value = 16381
