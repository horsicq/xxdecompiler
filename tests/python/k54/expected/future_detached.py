# INCOMPLETE Python module; marked fallback bodies are not recovered source
from __future__ import annotations
# source traversal would change name/local/constant table order
...
# CPython 3.14, first line 1; 46 code bytes
# 000000  RESUME 0
# 000002  LOAD_SMALL_INT 0
# 000004  LOAD_CONST 1 (<marshal kind 14, count 1>)
# 000006  IMPORT_NAME 0 (__future__)
# 000008  IMPORT_FROM 1 (annotations)
# 000010  STORE_NAME 1 (annotations)
# 000012  POP_TOP
# 000014  LOAD_CONST 7 (<marshal kind 7, count 5>)
# 000016  STORE_NAME 2 (RETAINED)
# 000018  LOAD_CONST 2 (<marshal kind 19, count 0>)
# 000020  MAKE_FUNCTION
# 000022  LOAD_CONST 3 (<marshal kind 19, count 0>)
# 000024  MAKE_FUNCTION
# 000026  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000028  STORE_NAME 3 (convert)
# 000030  LOAD_CONST 4 (<marshal kind 19, count 0>)
# 000032  MAKE_FUNCTION
# 000034  LOAD_CONST 5 (<marshal kind 19, count 0>)
# 000036  MAKE_FUNCTION
# 000038  SET_FUNCTION_ATTRIBUTE 16 (annotate)
# 000040  STORE_NAME 4 (after)
# 000042  LOAD_CONST 6 (None)
# 000044  RETURN_VALUE
# detached annotation signature recovered; defaults and decorators unknown
def convert(value: list[int]) -> dict[str, int] | None:
    return value
# detached annotation signature recovered; defaults and decorators unknown
def after(value: bytes) -> bytes:
    return value
