# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def consume(source):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy shared cleanup entry, pending exit or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 38 code bytes
    # 000000  BUILD_LIST 0 | 000002  STORE_FAST 1 (result) | 000004  LOAD_FAST 0 (source) | 000006  GET_AITER | 000008  SETUP_FINALLY 22 (to 32) | 000010  GET_ANEXT | 000012  LOAD_CONST 0 (None) | 000014  YIELD_FROM | 000016  POP_BLOCK | 000018  STORE_FAST 2 (value) | 000020  LOAD_FAST 1 (result) | 000022  LOAD_METHOD 0 (append) | 000024  LOAD_FAST 2 (value) | 000026  CALL_METHOD 1 | 000028  POP_TOP | 000030  JUMP_ABSOLUTE 8 (to 8) | 000032  END_ASYNC_FOR | 000034  LOAD_FAST 1 (result) | 000036  RETURN_VALUE | 
def following(value):
    return value - 31
