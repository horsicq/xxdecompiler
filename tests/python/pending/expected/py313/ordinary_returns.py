# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # implicit None continuation crosses an unproven protected branch
    ...
    # CPython 3.13, first line 5; 176 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (value)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 51 (to 118)
    # 000016  LOAD_FAST 0 (manager)
    # 000018  BEFORE_WITH
    # 000020  POP_TOP
    # 000022  LOAD_GLOBAL 1 (use + NULL)
    # 000032  LOAD_FAST 1 (value)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  CALL 2
    # 000058  POP_TOP
    # 000060  LOAD_GLOBAL 3 (finish + NULL)
    # 000070  LOAD_FAST 1 (value)
    # 000072  CALL 1
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_FALSE 12 (to 116)
    # 000092  LOAD_GLOBAL 5 (other + NULL)
    # 000102  LOAD_FAST 1 (value)
    # 000104  CALL 1
    # 000112  POP_TOP
    # 000114  RETURN_CONST 0 (None)
    # 000116  RETURN_CONST 0 (None)
    # 000118  LOAD_GLOBAL 5 (other + NULL)
    # 000128  LOAD_FAST 1 (value)
    # 000130  CALL 1
    # 000138  POP_TOP
    # 000140  RETURN_CONST 0 (None)
    # 000142  PUSH_EXC_INFO
    # 000144  WITH_EXCEPT_START
    # 000146  TO_BOOL
    # 000154  POP_JUMP_IF_TRUE 1 (to 160)
    # 000158  RERAISE 2
    # 000160  POP_TOP
    # 000162  POP_EXCEPT
    # 000164  POP_TOP
    # 000166  POP_TOP
    # 000168  JUMP_BACKWARD_NO_INTERRUPT 55 (to 60)
    # 000170  COPY 3
    # 000172  POP_EXCEPT
    # 000174  RERAISE 1
    # exception table: 11 encoded bytes (validated)
    # exception bytes +0: 8a 0c 41 07 03 c1 07 0a 41 15 07
