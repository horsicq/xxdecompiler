# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 5; 64 code bytes
    # 000000  LOAD_FAST 0 (manager)
    # 000002  SETUP_WITH 20 (to 44)
    # 000004  POP_TOP
    # 000006  LOAD_FAST 1 (value)
    # 000008  POP_JUMP_IF_FALSE 14 (to 28)
    # 000010  NOP
    # 000012  POP_BLOCK
    # 000014  LOAD_CONST 0 (None)
    # 000016  DUP_TOP
    # 000018  DUP_TOP
    # 000020  CALL_FUNCTION 3
    # 000022  POP_TOP
    # 000024  LOAD_CONST 0 (None)
    # 000026  RETURN_VALUE
    # 000028  POP_BLOCK
    # 000030  LOAD_CONST 0 (None)
    # 000032  DUP_TOP
    # 000034  DUP_TOP
    # 000036  CALL_FUNCTION 3
    # 000038  POP_TOP
    # 000040  LOAD_CONST 0 (None)
    # 000042  RETURN_VALUE
    # 000044  WITH_EXCEPT_START
    # 000046  POP_JUMP_IF_TRUE 25 (to 50)
    # 000048  RERAISE 1
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  POP_EXCEPT
    # 000058  POP_TOP
    # 000060  LOAD_CONST 0 (None)
    # 000062  RETURN_VALUE
