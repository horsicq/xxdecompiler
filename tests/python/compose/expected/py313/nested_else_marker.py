# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # nested handler exit retains an unproven else marker
    ...
    # CPython 3.13, first line 5; 180 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (fast + NULL)
    # 000016  LOAD_FAST 0 (value)
    # 000018  CALL 1
    # 000026  RETURN_VALUE
    # 000028  PUSH_EXC_INFO
    # 000030  LOAD_GLOBAL 2 (KeyError)
    # 000040  CHECK_EXC_MATCH
    # 000042  POP_JUMP_IF_FALSE 14 (to 74)
    # 000046  POP_TOP
    # 000048  LOAD_GLOBAL 5 (slow + NULL)
    # 000058  LOAD_FAST 0 (value)
    # 000060  CALL 1
    # 000068  STORE_FAST 1 (token)
    # 000070  POP_EXCEPT
    # 000072  JUMP_FORWARD 4 (to 82)
    # 000074  RERAISE 0
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  NOP
    # 000084  LOAD_FAST 1 (token)
    # 000086  TO_BOOL
    # 000094  POP_JUMP_IF_FALSE 11 (to 120)
    # 000098  LOAD_GLOBAL 7 (commit + NULL)
    # 000108  LOAD_FAST 1 (token)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  LOAD_FAST 0 (value)
    # 000122  RETURN_VALUE
    # 000124  PUSH_EXC_INFO
    # 000126  LOAD_GLOBAL 8 (ValueError)
    # 000136  CHECK_EXC_MATCH
    # 000138  POP_JUMP_IF_FALSE 15 (to 172)
    # 000142  POP_TOP
    # 000144  LOAD_GLOBAL 11 (report + NULL)
    # 000154  LOAD_FAST 0 (value)
    # 000156  CALL 1
    # 000164  POP_TOP
    # 000166  POP_EXCEPT
    # 000168  LOAD_FAST 0 (value)
    # 000170  RETURN_VALUE
    # 000172  RERAISE 0
    # 000174  COPY 3
    # 000176  POP_EXCEPT
    # 000178  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 83 0a 0e 00 8e 15 26 03 a3 02 3e 00 a5 01 26 03
    # exception bytes +16: a6 03 3e 00 be 15 41 17 03 c1 16 01 41 17 03
