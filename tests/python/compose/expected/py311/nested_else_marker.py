# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # nested handler exit retains an unproven else marker
    ...
    # CPython 3.11, first line 5; 202 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (NULL + fast)
    # 000018  LOAD_FAST 0 (value)
    # 000020  PRECALL 1
    # 000024  CALL 1
    # 000034  RETURN_VALUE
    # 000036  PUSH_EXC_INFO
    # 000038  LOAD_GLOBAL 2 (KeyError)
    # 000050  CHECK_EXC_MATCH
    # 000052  POP_JUMP_FORWARD_IF_FALSE 18 (to 90)
    # 000054  POP_TOP
    # 000056  LOAD_GLOBAL 5 (NULL + slow)
    # 000068  LOAD_FAST 0 (value)
    # 000070  PRECALL 1
    # 000074  CALL 1
    # 000084  STORE_FAST 1 (token)
    # 000086  POP_EXCEPT
    # 000088  JUMP_FORWARD 4 (to 98)
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # 000098  NOP
    # 000100  LOAD_FAST 1 (token)
    # 000102  POP_JUMP_FORWARD_IF_FALSE 15 (to 134)
    # 000104  LOAD_GLOBAL 7 (NULL + commit)
    # 000116  LOAD_FAST 1 (token)
    # 000118  PRECALL 1
    # 000122  CALL 1
    # 000132  POP_TOP
    # 000134  JUMP_FORWARD 31 (to 198)
    # 000136  PUSH_EXC_INFO
    # 000138  LOAD_GLOBAL 8 (ValueError)
    # 000150  CHECK_EXC_MATCH
    # 000152  POP_JUMP_FORWARD_IF_FALSE 18 (to 190)
    # 000154  POP_TOP
    # 000156  LOAD_GLOBAL 11 (NULL + report)
    # 000168  LOAD_FAST 0 (value)
    # 000170  PRECALL 1
    # 000174  CALL 1
    # 000184  POP_TOP
    # 000186  POP_EXCEPT
    # 000188  JUMP_FORWARD 4 (to 198)
    # 000190  RERAISE 0
    # 000192  COPY 3
    # 000194  POP_EXCEPT
    # 000196  RERAISE 1
    # 000198  LOAD_FAST 0 (value)
    # 000200  RETURN_VALUE
    # exception table: 34 encoded bytes (validated)
    # exception bytes +0: 83 0e 12 00 92 19 2e 03 ab 02 41 04 00 ad 01 2e
    # exception bytes +16: 03 ae 03 41 04 00 c1 04 19 41 20 03 c1 1f 01 41
    # exception bytes +32: 20 03
