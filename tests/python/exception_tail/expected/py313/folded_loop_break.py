# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # folded protected prologue has unproven NOP coverage
    ...
    # CPython 3.13, first line 3; 76 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (action)
    # 000008  PUSH_NULL
    # 000010  LOAD_CONST 1 (1)
    # 000012  CALL 1
    # 000020  POP_TOP
    # 000022  RETURN_CONST 0 (None)
    # 000024  PUSH_EXC_INFO
    # 000026  LOAD_GLOBAL 0 (LookupError)
    # 000036  CHECK_EXC_MATCH
    # 000038  POP_JUMP_IF_FALSE 11 (to 64)
    # 000042  POP_TOP
    # 000044  LOAD_FAST 0 (action)
    # 000046  PUSH_NULL
    # 000048  LOAD_CONST 2 (2)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  POP_EXCEPT
    # 000062  JUMP_FORWARD 4 (to 72)
    # 000064  RERAISE 0
    # 000066  COPY 3
    # 000068  POP_EXCEPT
    # 000070  RERAISE 1
    # 000072  JUMP_BACKWARD 36 (to 4)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 08 0c 00 8c 12 21 03 a0 01 21 03
