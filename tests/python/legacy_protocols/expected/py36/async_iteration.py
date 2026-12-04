# INCOMPLETE Python module; marked fallback bodies are not recovered source
async def consume(source):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # generator suspension/exception protocol shape is not proven
    ...
    # CPython 3.6, first line 3; 66 code bytes
    # 000000  BUILD_LIST 0 | 000002  STORE_FAST 1 (result) | 000004  SETUP_LOOP 56 (to 62) | 000006  LOAD_FAST 0 (source) | 000008  GET_AITER | 000010  LOAD_CONST 0 (None) | 000012  YIELD_FROM | 000014  SETUP_EXCEPT 12 (to 28) | 000016  GET_ANEXT | 000018  LOAD_CONST 0 (None) | 000020  YIELD_FROM | 000022  STORE_FAST 2 (value) | 000024  POP_BLOCK | 000026  JUMP_FORWARD 10 (to 38) | 000028  DUP_TOP | 000030  LOAD_GLOBAL 0 (StopAsyncIteration) | 000032  COMPARE_OP 10 (exception match) | 000034  POP_JUMP_IF_TRUE 50 (to 50) | 000036  END_FINALLY | 000038  LOAD_FAST 1 (result) | 000040  LOAD_ATTR 1 (append) | 000042  LOAD_FAST 2 (value) | 000044  CALL_FUNCTION 1 | 000046  POP_TOP | 000048  JUMP_ABSOLUTE 14 (to 14) | 000050  POP_TOP | 000052  POP_TOP | 000054  POP_TOP | 000056  POP_EXCEPT | 000058  POP_TOP | 000060  POP_BLOCK | 000062  LOAD_FAST 1 (result) | 000064  RETURN_VALUE | 
def following(value):
    return value - 31
