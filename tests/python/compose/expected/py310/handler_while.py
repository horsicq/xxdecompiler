# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.10, first line 5; 58 code bytes
    # 000000  SETUP_FINALLY 7 (to 16)
    # 000002  LOAD_GLOBAL 0 (use)
    # 000004  LOAD_FAST 0 (value)
    # 000006  CALL_FUNCTION 1
    # 000008  POP_TOP
    # 000010  POP_BLOCK
    # 000012  LOAD_FAST 0 (value)
    # 000014  RETURN_VALUE
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 1 (ValueError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 28 (to 56)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 0 (value)
    # 000030  POP_JUMP_IF_FALSE 25 (to 50)
    # 000032  LOAD_GLOBAL 2 (step)
    # 000034  LOAD_FAST 0 (value)
    # 000036  CALL_FUNCTION 1
    # 000038  STORE_FAST 0 (value)
    # 000040  LOAD_FAST 0 (value)
    # 000042  POP_JUMP_IF_TRUE 16 (to 32)
    # 000044  POP_EXCEPT
    # 000046  LOAD_FAST 0 (value)
    # 000048  RETURN_VALUE
    # 000050  POP_EXCEPT
    # 000052  LOAD_FAST 0 (value)
    # 000054  RETURN_VALUE
    # 000056  RERAISE 0
