# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.10, first line 5; 80 code bytes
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
    # 000020  JUMP_IF_NOT_EXC_MATCH 39 (to 78)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 0 (value)
    # 000030  POP_JUMP_IF_FALSE 36 (to 72)
    # 000032  SETUP_FINALLY 8 (to 50)
    # 000034  LOAD_GLOBAL 2 (repair)
    # 000036  LOAD_FAST 0 (value)
    # 000038  CALL_FUNCTION 1
    # 000040  POP_TOP
    # 000042  POP_BLOCK
    # 000044  POP_EXCEPT
    # 000046  LOAD_FAST 0 (value)
    # 000048  RETURN_VALUE
    # 000050  DUP_TOP
    # 000052  LOAD_GLOBAL 3 (KeyError)
    # 000054  JUMP_IF_NOT_EXC_MATCH 35 (to 70)
    # 000056  POP_TOP
    # 000058  POP_TOP
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  POP_EXCEPT
    # 000066  LOAD_FAST 0 (value)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
    # 000072  POP_EXCEPT
    # 000074  LOAD_FAST 0 (value)
    # 000076  RETURN_VALUE
    # 000078  RERAISE 0
