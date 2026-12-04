# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 5; 176 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (value)
    # 000008  TO_BOOL
    # 000016  POP_JUMP_IF_FALSE 22 (to 64)
    # 000020  LOAD_GLOBAL 1 (use + NULL)
    # 000030  LOAD_FAST 0 (value)
    # 000032  CALL 1
    # 000040  LOAD_GLOBAL 3 (cleanup + NULL)
    # 000050  LOAD_FAST 0 (value)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  RETURN_VALUE
    # 000064  NOP
    # 000066  LOAD_GLOBAL 3 (cleanup + NULL)
    # 000076  LOAD_FAST 0 (value)
    # 000078  CALL 1
    # 000086  POP_TOP
    # 000088  RETURN_CONST 0 (None)
    # 000090  PUSH_EXC_INFO
    # 000092  LOAD_GLOBAL 4 (ValueError)
    # 000102  CHECK_EXC_MATCH
    # 000104  POP_JUMP_IF_FALSE 14 (to 136)
    # 000108  POP_TOP
    # 000110  LOAD_GLOBAL 7 (handle + NULL)
    # 000120  LOAD_FAST 0 (value)
    # 000122  CALL 1
    # 000130  POP_TOP
    # 000132  POP_EXCEPT
    # 000134  JUMP_BACKWARD_NO_INTERRUPT 35 (to 66)
    # 000136  RERAISE 0
    # 000138  COPY 3
    # 000140  POP_EXCEPT
    # 000142  RERAISE 1
    # 000144  PUSH_EXC_INFO
    # 000146  LOAD_GLOBAL 3 (cleanup + NULL)
    # 000156  LOAD_FAST 0 (value)
    # 000158  CALL 1
    # 000166  POP_TOP
    # 000168  RERAISE 0
    # 000170  COPY 3
    # 000172  POP_EXCEPT
    # 000174  RERAISE 1
    # exception table: 38 encoded bytes (validated)
    # exception bytes +0: 83 11 2d 00 a0 01 41 08 00 ad 15 41 05 03 c1 02
    # exception bytes +16: 02 41 08 00 c1 04 01 41 05 03 c1 05 03 41 08 00
    # exception bytes +32: c1 08 0d 41 15 03
