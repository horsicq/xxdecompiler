# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 5; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (manager)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (value)
    # 000010  POP_JUMP_FORWARD_IF_FALSE 14 (to 40)
    # 000012  NOP
    # 000014  LOAD_CONST 0 (None)
    # 000016  LOAD_CONST 0 (None)
    # 000018  LOAD_CONST 0 (None)
    # 000020  PRECALL 2
    # 000024  CALL 2
    # 000034  POP_TOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  RETURN_VALUE
    # 000040  NOP
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  PRECALL 2
    # 000052  CALL 2
    # 000062  POP_TOP
    # 000064  LOAD_CONST 0 (None)
    # 000066  RETURN_VALUE
    # 000068  PUSH_EXC_INFO
    # 000070  WITH_EXCEPT_START
    # 000072  POP_JUMP_FORWARD_IF_TRUE 4 (to 82)
    # 000074  RERAISE 2
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  POP_TOP
    # 000088  POP_TOP
    # 000090  LOAD_CONST 0 (None)
    # 000092  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 83 04 22 03 a2 04 26 07 a9 01 26 07
