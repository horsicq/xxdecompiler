# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def returns_none(manager, operation):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy async with shared exit, await or suite boundary is not proven
    ...
    # CPython 3.8, first line 3; 56 code bytes
    # 000000  LOAD_FAST 0 (manager) | 000002  BEFORE_ASYNC_WITH | 000004  GET_AWAITABLE | 000006  LOAD_CONST 0 (None) | 000008  YIELD_FROM | 000010  SETUP_ASYNC_WITH 28 (to 40) | 000012  POP_TOP | 000014  LOAD_FAST 1 (operation) | 000016  CALL_FUNCTION 0 | 000018  POP_TOP | 000020  POP_BLOCK | 000022  BEGIN_FINALLY | 000024  WITH_CLEANUP_START | 000026  GET_AWAITABLE | 000028  LOAD_CONST 0 (None) | 000030  YIELD_FROM | 000032  WITH_CLEANUP_FINISH | 000034  POP_FINALLY 0 | 000036  LOAD_CONST 0 (None) | 000038  RETURN_VALUE | 000040  WITH_CLEANUP_START | 000042  GET_AWAITABLE | 000044  LOAD_CONST 0 (None) | 000046  YIELD_FROM | 000048  WITH_CLEANUP_FINISH | 000050  END_FINALLY | 000052  LOAD_CONST 0 (None) | 000054  RETURN_VALUE | 
async def returns_value(manager, value):
    async with manager:
        return value
