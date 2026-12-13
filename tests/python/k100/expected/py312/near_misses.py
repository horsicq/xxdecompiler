# INCOMPLETE Python module; marked fallback bodies are not recovered source
def while_scan(items, known):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 6; 90 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  POP_JUMP_IF_FALSE 25 (to 58)
    # 000008  LOAD_FAST 0 (items)
    # 000010  LOAD_ATTR 1 (NULL|self + pop)
    # 000030  CALL 0
    # 000038  STORE_FAST 2 (item)
    # 000040  LOAD_FAST 2 (item)
    # 000042  LOAD_FAST 1 (known)
    # 000044  CONTAINS_OP 0
    # 000046  POP_JUMP_IF_FALSE 2 (to 52)
    # 000048  LOAD_FAST 2 (item)
    # 000050  RETURN_VALUE
    # 000052  LOAD_FAST 0 (items)
    # 000054  POP_JUMP_IF_FALSE 1 (to 58)
    # 000056  JUMP_BACKWARD 25 (to 8)
    # 000058  RETURN_CONST 0 (None)
    # 000060  PUSH_EXC_INFO
    # 000062  LOAD_GLOBAL 2 (KeyError)
    # 000072  CHECK_EXC_MATCH
    # 000074  POP_JUMP_IF_FALSE 3 (to 82)
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  RETURN_CONST 0 (None)
    # 000082  RERAISE 0
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 17 1e 00 9a 02 1e 00 9e 09 2a 03 a9 01 2a 03
async def async_scan(items, known):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # inverted identity/membership branch needs a proven positive region
    ...
    # CPython 3.12, first line 17; 92 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  NOP
    # 000008  LOAD_FAST 0 (items)
    # 000010  GET_AITER
    # 000012  GET_ANEXT
    # 000014  LOAD_CONST 0 (None)
    # 000016  SEND 3 (to 26)
    # 000020  YIELD_VALUE 4
    # 000022  RESUME 3
    # 000024  JUMP_BACKWARD_NO_INTERRUPT 5 (to 16)
    # 000026  END_SEND
    # 000028  STORE_FAST 2 (item)
    # 000030  LOAD_FAST 2 (item)
    # 000032  LOAD_FAST 1 (known)
    # 000034  CONTAINS_OP 0
    # 000036  POP_JUMP_IF_TRUE 1 (to 40)
    # 000038  JUMP_BACKWARD 14 (to 12)
    # 000040  LOAD_FAST 2 (item)
    # 000042  SWAP 2
    # 000044  POP_TOP
    # 000046  RETURN_VALUE
    # 000048  CLEANUP_THROW
    # 000050  JUMP_BACKWARD 13 (to 26)
    # 000052  END_ASYNC_FOR
    # 000054  NOP
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (KeyError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 3 (to 80)
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  RETURN_CONST 0 (None)
    # 000080  RERAISE 0
    # 000082  COPY 3
    # 000084  POP_EXCEPT
    # 000086  RERAISE 1
    # 000088  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000090  RERAISE 1
    # exception table: 60 encoded bytes (validated)
    # exception bytes +0: 82 01 2c 01 84 02 1d 00 86 04 1a 02 8a 01 18 06
    # exception bytes +16: 8b 03 1a 02 8e 05 1d 00 94 03 1d 00 97 01 2c 01
    # exception bytes +32: 98 01 1a 02 9a 01 1d 00 9c 01 2c 01 9d 09 29 03
    # exception bytes +48: a6 02 2c 01 a8 01 29 03 a9 03 2c 01
def nested_break(groups, known):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # inverted identity/membership branch needs a proven positive region
    ...
    # CPython 3.12, first line 27; 76 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (groups)
    # 000006  GET_ITER
    # 000008  FOR_ITER 15 (to 42)
    # 000012  STORE_FAST 2 (group)
    # 000014  LOAD_FAST 2 (group)
    # 000016  GET_ITER
    # 000018  FOR_ITER 8 (to 38)
    # 000022  STORE_FAST 3 (item)
    # 000024  LOAD_FAST 3 (item)
    # 000026  LOAD_FAST 1 (known)
    # 000028  CONTAINS_OP 0
    # 000030  POP_JUMP_IF_TRUE 1 (to 34)
    # 000032  JUMP_BACKWARD 8 (to 18)
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 15 (to 8)
    # 000038  END_FOR
    # 000040  JUMP_BACKWARD 17 (to 8)
    # 000042  END_FOR
    # 000044  RETURN_CONST 0 (None)
    # 000046  PUSH_EXC_INFO
    # 000048  LOAD_GLOBAL 0 (KeyError)
    # 000058  CHECK_EXC_MATCH
    # 000060  POP_JUMP_IF_FALSE 3 (to 68)
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  RETURN_CONST 0 (None)
    # 000068  RERAISE 0
    # 000070  COPY 3
    # 000072  POP_EXCEPT
    # 000074  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0e 17 00 91 05 17 00 97 09 23 03 a2 01 23 03
