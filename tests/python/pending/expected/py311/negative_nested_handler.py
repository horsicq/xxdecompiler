# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 5; 208 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (value)
    # 000008  POP_JUMP_FORWARD_IF_FALSE 30 (to 70)
    # 000010  LOAD_GLOBAL 1 (NULL + use)
    # 000022  LOAD_FAST 0 (value)
    # 000024  PRECALL 1
    # 000028  CALL 1
    # 000038  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000050  LOAD_FAST 0 (value)
    # 000052  PRECALL 1
    # 000056  CALL 1
    # 000066  POP_TOP
    # 000068  RETURN_VALUE
    # 000070  JUMP_FORWARD 31 (to 134)
    # 000072  PUSH_EXC_INFO
    # 000074  LOAD_GLOBAL 4 (ValueError)
    # 000086  CHECK_EXC_MATCH
    # 000088  POP_JUMP_FORWARD_IF_FALSE 18 (to 126)
    # 000090  POP_TOP
    # 000092  LOAD_GLOBAL 7 (NULL + handle)
    # 000104  LOAD_FAST 0 (value)
    # 000106  PRECALL 1
    # 000110  CALL 1
    # 000120  POP_TOP
    # 000122  POP_EXCEPT
    # 000124  JUMP_FORWARD 4 (to 134)
    # 000126  RERAISE 0
    # 000128  COPY 3
    # 000130  POP_EXCEPT
    # 000132  RERAISE 1
    # 000134  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000146  LOAD_FAST 0 (value)
    # 000148  PRECALL 1
    # 000152  CALL 1
    # 000162  POP_TOP
    # 000164  LOAD_CONST 0 (None)
    # 000166  RETURN_VALUE
    # 000168  PUSH_EXC_INFO
    # 000170  LOAD_GLOBAL 3 (NULL + cleanup)
    # 000182  LOAD_FAST 0 (value)
    # 000184  PRECALL 1
    # 000188  CALL 1
    # 000198  POP_TOP
    # 000200  RERAISE 0
    # 000202  COPY 3
    # 000204  POP_EXCEPT
    # 000206  RERAISE 1
    # exception table: 36 encoded bytes (validated)
    # exception bytes +0: 83 10 24 00 a3 01 41 14 00 a4 19 41 00 03 bd 02
    # exception bytes +16: 41 14 00 bf 01 41 00 03 c1 00 03 41 14 00 c1 14
    # exception bytes +32: 11 41 25 03
