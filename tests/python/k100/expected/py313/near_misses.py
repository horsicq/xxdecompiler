# INCOMPLETE Python module; marked fallback bodies are not recovered source
def while_scan(items, known):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 6; 116 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (items)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 32 (to 82)
    # 000018  LOAD_FAST 0 (items)
    # 000020  LOAD_ATTR 1 (pop + NULL|self)
    # 000040  CALL 0
    # 000048  STORE_FAST 2 (item)
    # 000050  LOAD_FAST_LOAD_FAST 33 (item, known)
    # 000052  CONTAINS_OP 0
    # 000056  POP_JUMP_IF_FALSE 2 (to 64)
    # 000060  LOAD_FAST 2 (item)
    # 000062  RETURN_VALUE
    # 000064  LOAD_FAST 0 (items)
    # 000066  TO_BOOL
    # 000074  POP_JUMP_IF_FALSE 2 (to 82)
    # 000078  JUMP_BACKWARD 32 (to 18)
    # 000082  RETURN_CONST 0 (None)
    # 000084  PUSH_EXC_INFO
    # 000086  LOAD_GLOBAL 2 (KeyError)
    # 000096  CHECK_EXC_MATCH
    # 000098  POP_JUMP_IF_FALSE 3 (to 108)
    # 000102  POP_TOP
    # 000104  POP_EXCEPT
    # 000106  RETURN_CONST 0 (None)
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 1d 2a 00 a0 07 2a 00 aa 0a 37 03 b6 01 37 03
async def async_scan(items, known):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # inverted identity/membership branch needs a proven positive region
    ...
    # CPython 3.13, first line 17; 96 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  NOP
    # 000008  LOAD_FAST 0 (items)
    # 000010  GET_AITER
    # 000012  GET_ANEXT
    # 000014  LOAD_CONST 0 (None)
    # 000016  SEND 3 (to 26)
    # 000020  YIELD_VALUE 1
    # 000022  RESUME 3
    # 000024  JUMP_BACKWARD_NO_INTERRUPT 5 (to 16)
    # 000026  END_SEND
    # 000028  STORE_FAST 2 (item)
    # 000030  LOAD_FAST_LOAD_FAST 33 (item, known)
    # 000032  CONTAINS_OP 0
    # 000036  POP_JUMP_IF_TRUE 2 (to 44)
    # 000040  JUMP_BACKWARD 16 (to 12)
    # 000044  LOAD_FAST 2 (item)
    # 000046  SWAP 2
    # 000048  POP_TOP
    # 000050  RETURN_VALUE
    # 000052  CLEANUP_THROW
    # 000054  JUMP_BACKWARD_NO_INTERRUPT 15 (to 26)
    # 000056  END_ASYNC_FOR
    # 000058  RETURN_CONST 0 (None)
    # 000060  PUSH_EXC_INFO
    # 000062  LOAD_GLOBAL 0 (KeyError)
    # 000072  CHECK_EXC_MATCH
    # 000074  POP_JUMP_IF_FALSE 3 (to 84)
    # 000078  POP_TOP
    # 000080  POP_EXCEPT
    # 000082  RETURN_CONST 0 (None)
    # 000084  RERAISE 0
    # 000086  COPY 3
    # 000088  POP_EXCEPT
    # 000090  RERAISE 1
    # 000092  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000094  RERAISE 1
    # exception table: 60 encoded bytes (validated)
    # exception bytes +0: 82 01 2e 01 84 02 1e 00 86 04 1c 02 8a 01 1a 06
    # exception bytes +16: 8b 03 1c 02 8e 04 1e 00 96 03 1e 00 99 01 2e 01
    # exception bytes +32: 9a 01 1c 02 9c 01 1e 00 9d 01 2e 01 9e 0a 2b 03
    # exception bytes +48: a8 02 2e 01 aa 01 2b 03 ab 03 2e 01
def nested_break(groups, known):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # inverted identity/membership branch needs a proven positive region
    ...
    # CPython 3.13, first line 27; 90 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (groups)
    # 000006  GET_ITER
    # 000008  FOR_ITER 20 (to 52)
    # 000012  STORE_FAST 2 (group)
    # 000014  LOAD_FAST 2 (group)
    # 000016  GET_ITER
    # 000018  FOR_ITER 11 (to 44)
    # 000022  STORE_FAST 3 (item)
    # 000024  LOAD_FAST_LOAD_FAST 49 (item, known)
    # 000026  CONTAINS_OP 0
    # 000030  POP_JUMP_IF_TRUE 2 (to 38)
    # 000034  JUMP_BACKWARD 10 (to 18)
    # 000038  POP_TOP
    # 000040  JUMP_BACKWARD 18 (to 8)
    # 000044  END_FOR
    # 000046  POP_TOP
    # 000048  JUMP_BACKWARD 22 (to 8)
    # 000052  END_FOR
    # 000054  POP_TOP
    # 000056  RETURN_CONST 0 (None)
    # 000058  PUSH_EXC_INFO
    # 000060  LOAD_GLOBAL 0 (KeyError)
    # 000070  CHECK_EXC_MATCH
    # 000072  POP_JUMP_IF_FALSE 3 (to 82)
    # 000076  POP_TOP
    # 000078  POP_EXCEPT
    # 000080  RETURN_CONST 0 (None)
    # 000082  RERAISE 0
    # 000084  COPY 3
    # 000086  POP_EXCEPT
    # 000088  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0d 1d 00 93 09 1d 00 9d 0a 2a 03 a9 01 2a 03
