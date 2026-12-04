# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 60 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 11 (<marshal kind 7, count 5>)
# 000004  STORE_NAME 0 (RETAINED)
# 000006  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000008  MAKE_FUNCTION
# 000010  STORE_NAME 1 (before)
# 000012  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000014  MAKE_FUNCTION
# 000016  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000018  MAKE_FUNCTION
# 000020  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000022  STORE_NAME 2 (first)
# 000024  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000026  MAKE_FUNCTION
# 000028  STORE_NAME 3 (middle)
# 000030  LOAD_CONST 5 (alternate)
# 000032  LOAD_CONST 6
# 000034  BUILD_MAP 1
# 000036  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000038  MAKE_FUNCTION
# 000040  LOAD_CONST 8 (<marshal kind 19, count 0>)
# 000042  MAKE_FUNCTION
# 000044  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000046  SET_FUNCTION_ATTRIBUTE 2 (kwdefaults)
# 000048  STORE_NAME 4 (second)
# 000050  LOAD_CONST 9 (<marshal kind 19, count 0>)
# 000052  MAKE_FUNCTION
# 000054  STORE_NAME 5 (after)
# 000056  LOAD_CONST 10 (None)
# 000058  RETURN_VALUE
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def before(value):
    return value
# detached annotation signature recovered; defaults and decorators unknown
def first(value: int) -> int:
    return value
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def middle(value):
    return value
# detached annotation signature recovered; defaults and decorators unknown
def second(value: str, *, alternate: str) -> str:
    return value
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def after(value):
    return value
