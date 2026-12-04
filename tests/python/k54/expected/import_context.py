# INCOMPLETE Python module; marked fallback bodies are not recovered source
from __future__ import annotations
import json as codec
def factory(reader):
    class Renderer:
        # FALLBACK code object 2; creation site recovered; body unavailable
        # constant first-use order retains optimizer history
        ...
        if False:
            reader
        # CPython 3.14, first line 8; 46 code bytes
        # 000000  COPY_FREE_VARS 1
        # 000002  RESUME 0
        # 000004  LOAD_NAME 0 (__name__)
        # 000006  STORE_NAME 1 (__module__)
        # 000008  LOAD_CONST 0 (factory.<locals>.Renderer)
        # 000010  STORE_NAME 2 (__qualname__)
        # 000012  LOAD_SMALL_INT 8
        # 000014  STORE_NAME 3 (__firstlineno__)
        # 000016  LOAD_CONST 5 (<marshal kind 7, count 5>)
        # 000018  STORE_NAME 4 (retained)
        # 000020  LOAD_CONST 1 (<marshal kind 19, count 0>)
        # 000022  MAKE_FUNCTION
        # 000024  LOAD_FAST_BORROW 0 (reader)
        # 000026  BUILD_TUPLE 1
        # 000028  LOAD_CONST 2 (<marshal kind 19, count 0>)
        # 000030  MAKE_FUNCTION
        # 000032  SET_FUNCTION_ATTRIBUTE 8 (closure)
        # 000034  SET_FUNCTION_ATTRIBUTE 16 (annotate)
        # 000036  STORE_NAME 5 (emit)
        # 000038  LOAD_CONST 3 (<marshal kind 14, count 0>)
        # 000040  STORE_NAME 6 (__static_attributes__)
        # 000042  LOAD_CONST 4 (None)
        # 000044  RETURN_VALUE
        # detached annotation signature recovered; defaults and decorators unknown
        def emit(self, value: object) -> str:
            return codec.dumps(value, default=reader)
    return Renderer
