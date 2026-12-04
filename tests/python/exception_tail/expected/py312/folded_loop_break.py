# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # folded protected prologue has unproven NOP coverage
    ...
    # CPython 3.12, first line 3; 72 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 0 (action)
    # 000010  LOAD_CONST 1 (1)
    # 000012  CALL 1
    # 000020  POP_TOP
    # 000022  RETURN_CONST 0 (None)
    # 000024  PUSH_EXC_INFO
    # 000026  LOAD_GLOBAL 0 (LookupError)
    # 000036  CHECK_EXC_MATCH
    # 000038  POP_JUMP_IF_FALSE 11 (to 62)
    # 000040  POP_TOP
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 0 (action)
    # 000046  LOAD_CONST 2 (2)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  POP_EXCEPT
    # 000060  JUMP_FORWARD 4 (to 70)
    # 000062  RERAISE 0
    # 000064  COPY 3
    # 000066  POP_EXCEPT
    # 000068  RERAISE 1
    # 000070  JUMP_BACKWARD 34 (to 4)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 08 0c 00 8c 11 20 03 9f 01 20 03
