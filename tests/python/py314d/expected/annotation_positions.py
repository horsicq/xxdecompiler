# INCOMPLETE Python module; marked fallback bodies are not recovered source
# unused constant slot requires optimizer-history recovery
...
# CPython 3.14, first line 1; 34 code bytes
# 000000  RESUME 0
# 000002  LOAD_CONST 6 (3.75)
# 000004  STORE_NAME 0 (opaque_seed)
# 000006  LOAD_CONST 1 (<marshal kind 19, count 0>)
# 000008  MAKE_FUNCTION
# 000010  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000012  MAKE_FUNCTION
# 000014  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000016  STORE_NAME 1 (left)
# 000018  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000020  MAKE_FUNCTION
# 000022  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000024  MAKE_FUNCTION
# 000026  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000028  STORE_NAME 2 (right)
# 000030  LOAD_CONST 5 (None)
# 000032  RETURN_VALUE
# detached annotation signature recovered; defaults and decorators unknown
def left(value: int) -> str:
    return str(value)
# detached annotation signature recovered; defaults and decorators unknown
def right(value: str) -> int:
    return len(value)
