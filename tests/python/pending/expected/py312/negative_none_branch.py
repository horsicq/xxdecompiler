# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 5; 76 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (manager)
    # 000004  BEFORE_WITH
    # 000006  POP_TOP
    # 000008  LOAD_FAST 1 (value)
    # 000010  POP_JUMP_IF_FALSE 10 (to 32)
    # 000012  NOP
    # 000014  LOAD_CONST 0 (None)
    # 000016  LOAD_CONST 0 (None)
    # 000018  LOAD_CONST 0 (None)
    # 000020  CALL 2
    # 000028  POP_TOP
    # 000030  RETURN_CONST 0 (None)
    # 000032  NOP
    # 000034  LOAD_CONST 0 (None)
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  CALL 2
    # 000048  POP_TOP
    # 000050  RETURN_CONST 0 (None)
    # 000052  PUSH_EXC_INFO
    # 000054  WITH_EXCEPT_START
    # 000056  POP_JUMP_IF_TRUE 1 (to 60)
    # 000058  RERAISE 2
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  POP_TOP
    # 000066  POP_TOP
    # 000068  RETURN_CONST 0 (None)
    # 000070  COPY 3
    # 000072  POP_EXCEPT
    # 000074  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 83 04 1a 03 9a 05 23 07
