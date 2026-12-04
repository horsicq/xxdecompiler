# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def consume(source):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # generator suspension/exception protocol shape is not proven
    ...
    # CPython 3.7, first line 3; 62 code bytes
    # 000000  BUILD_LIST 0 | 000002  STORE_FAST 1 (result) | 000004  SETUP_LOOP 52 (to 58) | 000006  LOAD_FAST 0 (source) | 000008  GET_AITER | 000010  SETUP_EXCEPT 12 (to 24) | 000012  GET_ANEXT | 000014  LOAD_CONST 0 (None) | 000016  YIELD_FROM | 000018  STORE_FAST 2 (value) | 000020  POP_BLOCK | 000022  JUMP_FORWARD 10 (to 34) | 000024  DUP_TOP | 000026  LOAD_GLOBAL 0 (StopAsyncIteration) | 000028  COMPARE_OP 10 (exception match) | 000030  POP_JUMP_IF_TRUE 46 (to 46) | 000032  END_FINALLY | 000034  LOAD_FAST 1 (result) | 000036  LOAD_METHOD 1 (append) | 000038  LOAD_FAST 2 (value) | 000040  CALL_METHOD 1 | 000042  POP_TOP | 000044  JUMP_ABSOLUTE 10 (to 10) | 000046  POP_TOP | 000048  POP_TOP | 000050  POP_TOP | 000052  POP_EXCEPT | 000054  POP_TOP | 000056  POP_BLOCK | 000058  LOAD_FAST 1 (result) | 000060  RETURN_VALUE | 
def following(value):
    return value - 31
