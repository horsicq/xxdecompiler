# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 3; 58 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 0 (action)
    # 000010  PRECALL 0
    # 000014  CALL 0
    # 000024  RETURN_VALUE
    # 000026  PUSH_EXC_INFO
    # 000028  LOAD_GLOBAL 0 (LookupError)
    # 000040  CHECK_EXC_MATCH
    # 000042  POP_JUMP_FORWARD_IF_FALSE 3 (to 50)
    # 000044  POP_TOP
    # 000046  POP_EXCEPT
    # 000048  JUMP_BACKWARD 24 (to 2)
    # 000050  RERAISE 0
    # 000052  COPY 3
    # 000054  POP_EXCEPT
    # 000056  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 09 0d 00 8d 0a 1a 03 99 01 1a 03
