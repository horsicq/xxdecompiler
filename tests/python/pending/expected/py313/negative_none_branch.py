# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 5; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (manager)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (value)
    # 000010  TO_BOOL
    # 000018  POP_JUMP_IF_FALSE 10 (to 42)
    # 000022  NOP
    # 000024  LOAD_CONST 0 (None)
    # 000026  LOAD_CONST 0 (None)
    # 000028  LOAD_CONST 0 (None)
    # 000030  CALL 2
    # 000038  POP_TOP
    # 000040  RETURN_CONST 0 (None)
    # 000042  NOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  CALL 2
    # 000058  POP_TOP
    # 000060  RETURN_CONST 0 (None)
    # 000062  PUSH_EXC_INFO
    # 000064  WITH_EXCEPT_START
    # 000066  TO_BOOL
    # 000074  POP_JUMP_IF_TRUE 1 (to 80)
    # 000078  RERAISE 2
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  POP_TOP
    # 000086  POP_TOP
    # 000088  RETURN_CONST 0 (None)
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 09 1f 03 9f 0a 2d 07
