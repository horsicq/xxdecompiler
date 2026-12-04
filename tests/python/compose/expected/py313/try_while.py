# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 5; 154 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (value)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 39 (to 96)
    # 000018  LOAD_GLOBAL 1 (stop + NULL)
    # 000028  LOAD_FAST 0 (value)
    # 000030  CALL 1
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_FALSE 3 (to 56)
    # 000050  NOP
    # 000052  LOAD_FAST 0 (value)
    # 000054  RETURN_VALUE
    # 000056  LOAD_GLOBAL 3 (step + NULL)
    # 000066  LOAD_FAST 0 (value)
    # 000068  CALL 1
    # 000076  STORE_FAST 0 (value)
    # 000078  LOAD_FAST 0 (value)
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_FALSE 2 (to 96)
    # 000092  JUMP_BACKWARD 39 (to 18)
    # 000096  LOAD_FAST 0 (value)
    # 000098  RETURN_VALUE
    # 000100  PUSH_EXC_INFO
    # 000102  LOAD_GLOBAL 4 (ValueError)
    # 000112  CHECK_EXC_MATCH
    # 000114  POP_JUMP_IF_FALSE 14 (to 146)
    # 000118  POP_TOP
    # 000120  LOAD_GLOBAL 7 (recover + NULL)
    # 000130  CALL 0
    # 000138  POP_TOP
    # 000140  POP_EXCEPT
    # 000142  LOAD_FAST 0 (value)
    # 000144  RETURN_VALUE
    # 000146  RERAISE 0
    # 000148  COPY 3
    # 000150  POP_EXCEPT
    # 000152  RERAISE 1
    # exception table: 19 encoded bytes (validated)
    # exception bytes +0: 82 17 32 00 9c 12 32 00 b2 14 41 0a 03 c1 09 01
    # exception bytes +16: 41 0a 03
