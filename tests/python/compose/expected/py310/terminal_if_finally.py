# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.10, first line 5; 76 code bytes
    # 000000  SETUP_FINALLY 33 (to 68)
    # 000002  SETUP_FINALLY 8 (to 20)
    # 000004  LOAD_FAST 0 (value)
    # 000006  POP_JUMP_IF_FALSE 8 (to 16)
    # 000008  LOAD_GLOBAL 0 (RuntimeError)
    # 000010  LOAD_FAST 0 (value)
    # 000012  CALL_FUNCTION 1
    # 000014  RAISE_VARARGS 1
    # 000016  POP_BLOCK
    # 000018  JUMP_FORWARD 9 (to 38)
    # 000020  DUP_TOP
    # 000022  LOAD_GLOBAL 1 (ValueError)
    # 000024  JUMP_IF_NOT_EXC_MATCH 18 (to 36)
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  POP_TOP
    # 000032  POP_EXCEPT
    # 000034  JUMP_FORWARD 10 (to 56)
    # 000036  RERAISE 0
    # 000038  LOAD_GLOBAL 2 (commit)
    # 000040  CALL_FUNCTION 0
    # 000042  POP_TOP
    # 000044  POP_BLOCK
    # 000046  LOAD_GLOBAL 3 (cleanup)
    # 000048  CALL_FUNCTION 0
    # 000050  POP_TOP
    # 000052  LOAD_FAST 0 (value)
    # 000054  RETURN_VALUE
    # 000056  POP_BLOCK
    # 000058  LOAD_GLOBAL 3 (cleanup)
    # 000060  CALL_FUNCTION 0
    # 000062  POP_TOP
    # 000064  LOAD_FAST 0 (value)
    # 000066  RETURN_VALUE
    # 000068  LOAD_GLOBAL 3 (cleanup)
    # 000070  CALL_FUNCTION 0
    # 000072  POP_TOP
    # 000074  RERAISE 0
