# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 52 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 9 (<marshal kind 7, count 5>)
# 000004  STORE_NAME 0 (RETAINED)
# 000006  LOAD_CONST 10 (<marshal kind 14, count 1>)
# 000008  LOAD_CONST 1 (mode)
# 000010  LOAD_CONST 2 (r)
# 000012  BUILD_MAP 1
# 000014  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000016  MAKE_FUNCTION
# 000018  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000020  MAKE_FUNCTION
# 000022  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000024  SET_FUNCTION_ATTRIBUTE 2 (kwdefaults)
# 000026  SET_FUNCTION_ATTRIBUTE 1 (defaults)
# 000028  STORE_NAME 1 (convert)
# 000030  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000032  MAKE_FUNCTION
# 000034  LOAD_CONST 6 (<marshal kind 19, count 0>)
# 000036  MAKE_FUNCTION
# 000038  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000040  STORE_NAME 2 (combine)
# 000042  LOAD_CONST 7 (<marshal kind 19, count 0>)
# 000044  MAKE_FUNCTION
# 000046  STORE_NAME 3 (later)
# 000048  LOAD_CONST 8 (None)
# 000050  RETURN_VALUE
# detached annotation signature recovered; defaults and decorators unknown
def convert(value: list[str], /, limit: int, *, mode: str) -> tuple[str, ...]:
    return tuple(value)
# detached annotation signature recovered; defaults and decorators unknown
def combine(left: int, *values: int, **options: str) -> int:
    return left
# detached definition; creation site is inside a fallback body: defaults, annotations, decorators and bases unknown
def later(value):
    return value
