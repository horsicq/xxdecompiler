# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 5; 120 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (value)
    # 000006  POP_JUMP_IF_FALSE 28 (to 64)
    # 000008  LOAD_GLOBAL 1 (NULL + stop)
    # 000018  LOAD_FAST 0 (value)
    # 000020  CALL 1
    # 000028  POP_JUMP_IF_FALSE 3 (to 36)
    # 000030  NOP
    # 000032  LOAD_FAST 0 (value)
    # 000034  RETURN_VALUE
    # 000036  LOAD_GLOBAL 3 (NULL + step)
    # 000046  LOAD_FAST 0 (value)
    # 000048  CALL 1
    # 000056  STORE_FAST 0 (value)
    # 000058  LOAD_FAST 0 (value)
    # 000060  POP_JUMP_IF_FALSE 1 (to 64)
    # 000062  JUMP_BACKWARD 28 (to 8)
    # 000064  LOAD_FAST 0 (value)
    # 000066  RETURN_VALUE
    # 000068  PUSH_EXC_INFO
    # 000070  LOAD_GLOBAL 4 (ValueError)
    # 000080  CHECK_EXC_MATCH
    # 000082  POP_JUMP_IF_FALSE 14 (to 112)
    # 000084  POP_TOP
    # 000086  LOAD_GLOBAL 7 (NULL + recover)
    # 000096  CALL 0
    # 000104  POP_TOP
    # 000106  POP_EXCEPT
    # 000108  LOAD_FAST 0 (value)
    # 000110  RETURN_VALUE
    # 000112  RERAISE 0
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 0d 22 00 92 0d 22 00 a2 13 39 03 b8 01 39 03
