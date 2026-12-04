# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.12, first line 3; 110 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (flag)
    # 000004  POP_JUMP_IF_FALSE 13 (to 32)
    # 000006  NOP
    # 000008  NOP
    # 000010  PUSH_NULL
    # 000012  LOAD_FAST 0 (action)
    # 000014  CALL 0
    # 000022  POP_TOP
    # 000024  LOAD_FAST 1 (flag)
    # 000026  POP_JUMP_IF_FALSE 1 (to 30)
    # 000028  JUMP_BACKWARD 12 (to 6)
    # 000030  RETURN_CONST 0 (None)
    # 000032  RETURN_CONST 0 (None)
    # 000034  PUSH_EXC_INFO
    # 000036  LOAD_GLOBAL 0 (LookupError)
    # 000046  CHECK_EXC_MATCH
    # 000048  POP_JUMP_IF_FALSE 11 (to 72)
    # 000050  POP_TOP
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 0 (action)
    # 000056  LOAD_CONST 1 (1)
    # 000058  CALL 1
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  JUMP_BACKWARD 24 (to 24)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # 000080  PUSH_EXC_INFO
    # 000082  POP_TOP
    # 000084  PUSH_NULL
    # 000086  LOAD_FAST 0 (action)
    # 000088  LOAD_CONST 2 (2)
    # 000090  CALL 1
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  JUMP_BACKWARD 40 (to 24)
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 85 07 11 00 91 11 25 03 a2 02 28 00 a4 01 25 03
    # exception bytes +16: a5 03 28 00 a8 0a 34 03
