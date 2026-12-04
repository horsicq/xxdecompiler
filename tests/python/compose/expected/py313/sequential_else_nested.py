# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # reachable instruction has no source or machinery claim
    ...
    # CPython 3.13, first line 5; 148 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (read + NULL)
    # 000014  LOAD_FAST 0 (value)
    # 000016  CALL 1
    # 000024  STORE_FAST 1 (mode)
    # 000026  LOAD_GLOBAL 3 (prepare + NULL)
    # 000036  LOAD_FAST 0 (value)
    # 000038  CALL 1
    # 000046  POP_TOP
    # 000048  NOP
    # 000050  LOAD_GLOBAL 5 (commit + NULL)
    # 000060  LOAD_FAST 0 (value)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  LOAD_FAST 1 (mode)
    # 000074  RETURN_VALUE
    # 000076  PUSH_EXC_INFO
    # 000078  LOAD_GLOBAL 6 (KeyError)
    # 000088  CHECK_EXC_MATCH
    # 000090  POP_JUMP_IF_FALSE 4 (to 102)
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  LOAD_FAST 1 (mode)
    # 000100  RETURN_VALUE
    # 000102  RERAISE 0
    # 000104  COPY 3
    # 000106  POP_EXCEPT
    # 000108  RERAISE 1
    # 000110  PUSH_EXC_INFO
    # 000112  LOAD_GLOBAL 8 (ValueError)
    # 000122  CHECK_EXC_MATCH
    # 000124  POP_JUMP_IF_FALSE 6 (to 140)
    # 000128  POP_TOP
    # 000130  LOAD_CONST 1 (0)
    # 000132  STORE_FAST 1 (mode)
    # 000134  POP_EXCEPT
    # 000136  LOAD_FAST 1 (mode)
    # 000138  RETURN_VALUE
    # 000140  RERAISE 0
    # 000142  COPY 3
    # 000144  POP_EXCEPT
    # 000146  RERAISE 1
    # exception table: 27 encoded bytes (validated)
    # exception bytes +0: 82 0b 37 00 99 0b 26 00 a6 0a 34 03 b3 01 34 03
    # exception bytes +16: b7 0c 41 07 03 c1 06 01 41 07 03
