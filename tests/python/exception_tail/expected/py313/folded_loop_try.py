# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 3; 54 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_FAST 0 (action)
    # 000008  PUSH_NULL
    # 000010  CALL 0
    # 000018  RETURN_VALUE
    # 000020  PUSH_EXC_INFO
    # 000022  LOAD_GLOBAL 0 (LookupError)
    # 000032  CHECK_EXC_MATCH
    # 000034  POP_JUMP_IF_FALSE 4 (to 46)
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_BACKWARD 22 (to 2)
    # 000046  RERAISE 0
    # 000048  COPY 3
    # 000050  POP_EXCEPT
    # 000052  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 06 0a 00 8a 0a 18 03 97 01 18 03
