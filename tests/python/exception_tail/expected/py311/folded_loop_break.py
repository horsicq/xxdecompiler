# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # folded protected prologue has unproven NOP coverage
    ...
    # CPython 3.11, first line 3; 88 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 0 (action)
    # 000010  LOAD_CONST 2 (1)
    # 000012  PRECALL 1
    # 000016  CALL 1
    # 000026  POP_TOP
    # 000028  LOAD_CONST 0 (None)
    # 000030  RETURN_VALUE
    # 000032  PUSH_EXC_INFO
    # 000034  LOAD_GLOBAL 0 (LookupError)
    # 000046  CHECK_EXC_MATCH
    # 000048  POP_JUMP_FORWARD_IF_FALSE 14 (to 78)
    # 000050  POP_TOP
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 0 (action)
    # 000056  LOAD_CONST 3 (2)
    # 000058  PRECALL 1
    # 000062  CALL 1
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  JUMP_FORWARD 4 (to 86)
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # 000086  JUMP_BACKWARD 42 (to 4)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 0b 10 00 90 15 28 03 a7 01 28 03
