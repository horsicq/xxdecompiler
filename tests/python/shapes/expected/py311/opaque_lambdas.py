# INCOMPLETE Python module; marked fallback bodies are not recovered source
# source constant/expression/signature is not faithfully representable
...
# CPython 3.11, first line 1; 48 code bytes
# 000000  RESUME 0
# 000002  LOAD_ASSERTION_ERROR
# 000004  POP_TOP
# 000006  LOAD_CONST 0 (<marshal kind 19, count 0>)
# 000008  MAKE_FUNCTION 0
# 000010  STORE_NAME 0 (first)
# 000012  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000014  MAKE_FUNCTION 0
# 000016  STORE_NAME 1 (second)
# 000018  PUSH_NULL
# 000020  LOAD_BUILD_CLASS
# 000022  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000024  MAKE_FUNCTION 0
# 000026  LOAD_CONST 3 (Following)
# 000028  PRECALL 2
# 000032  CALL 2
# 000042  STORE_NAME 2 (Following)
# 000044  LOAD_CONST 4 (None)
# 000046  RETURN_VALUE
# FALLBACK detached lambda; creation facts unknown
(lambda value: (
# FALLBACK lambda code object 1; creation site unknown; body unavailable
# 
# CPython 3.11, first line 3; 10 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 1 (-0)
# 000004  LOAD_FAST 0 (value)
# 000006  BUILD_TUPLE 2
# 000008  RETURN_VALUE
(... if True else ())) )
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
(lambda value: value + 1)
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
class Following:
    value = 16381
