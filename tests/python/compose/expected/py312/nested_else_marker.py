# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # nested handler exit retains an unproven else marker
    ...
    # CPython 3.12, first line 5; 166 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (NULL + fast)
    # 000016  LOAD_FAST 0 (value)
    # 000018  CALL 1
    # 000026  RETURN_VALUE
    # 000028  PUSH_EXC_INFO
    # 000030  LOAD_GLOBAL 2 (KeyError)
    # 000040  CHECK_EXC_MATCH
    # 000042  POP_JUMP_IF_FALSE 14 (to 72)
    # 000044  POP_TOP
    # 000046  LOAD_GLOBAL 5 (NULL + slow)
    # 000056  LOAD_FAST 0 (value)
    # 000058  CALL 1
    # 000066  STORE_FAST 1 (token)
    # 000068  POP_EXCEPT
    # 000070  JUMP_FORWARD 4 (to 80)
    # 000072  RERAISE 0
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # 000080  NOP
    # 000082  LOAD_FAST 1 (token)
    # 000084  POP_JUMP_IF_FALSE 11 (to 108)
    # 000086  LOAD_GLOBAL 7 (NULL + commit)
    # 000096  LOAD_FAST 1 (token)
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  LOAD_FAST 0 (value)
    # 000110  RETURN_VALUE
    # 000112  PUSH_EXC_INFO
    # 000114  LOAD_GLOBAL 8 (ValueError)
    # 000124  CHECK_EXC_MATCH
    # 000126  POP_JUMP_IF_FALSE 15 (to 158)
    # 000128  POP_TOP
    # 000130  LOAD_GLOBAL 11 (NULL + report)
    # 000140  LOAD_FAST 0 (value)
    # 000142  CALL 1
    # 000150  POP_TOP
    # 000152  POP_EXCEPT
    # 000154  LOAD_FAST 0 (value)
    # 000156  RETURN_VALUE
    # 000158  RERAISE 0
    # 000160  COPY 3
    # 000162  POP_EXCEPT
    # 000164  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 83 0a 0e 00 8e 14 25 03 a2 02 38 00 a4 01 25 03
    # exception bytes +16: a5 03 38 00 b8 14 41 10 03 c1 0f 01 41 10 03
