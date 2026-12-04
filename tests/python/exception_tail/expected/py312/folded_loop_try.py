# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 3; 50 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 0 (action)
    # 000010  CALL 0
    # 000018  RETURN_VALUE
    # 000020  PUSH_EXC_INFO
    # 000022  LOAD_GLOBAL 0 (LookupError)
    # 000032  CHECK_EXC_MATCH
    # 000034  POP_JUMP_IF_FALSE 3 (to 42)
    # 000036  POP_TOP
    # 000038  POP_EXCEPT
    # 000040  JUMP_BACKWARD 20 (to 2)
    # 000042  RERAISE 0
    # 000044  COPY 3
    # 000046  POP_EXCEPT
    # 000048  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 06 0a 00 8a 09 16 03 95 01 16 03
