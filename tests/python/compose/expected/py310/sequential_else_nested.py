# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # effectful continuation after restoring exception state is not factored
    ...
    # CPython 3.10, first line 5; 82 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  LOAD_GLOBAL 0 (read)
    # 000004  LOAD_FAST 0 (value)
    # 000006  CALL_FUNCTION 1
    # 000008  STORE_FAST 1 (mode)
    # 000010  POP_BLOCK
    # 000012  JUMP_FORWARD 12 (to 38)
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 1 (ValueError)
    # 000018  JUMP_IF_NOT_EXC_MATCH 18 (to 36)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_CONST 1 (0)
    # 000028  STORE_FAST 1 (mode)
    # 000030  POP_EXCEPT
    # 000032  LOAD_FAST 1 (mode)
    # 000034  RETURN_VALUE
    # 000036  RERAISE 0
    # 000038  LOAD_GLOBAL 2 (prepare)
    # 000040  LOAD_FAST 0 (value)
    # 000042  CALL_FUNCTION 1
    # 000044  POP_TOP
    # 000046  SETUP_FINALLY 7 (to 62)
    # 000048  LOAD_GLOBAL 3 (commit)
    # 000050  LOAD_FAST 0 (value)
    # 000052  CALL_FUNCTION 1
    # 000054  POP_TOP
    # 000056  POP_BLOCK
    # 000058  LOAD_FAST 1 (mode)
    # 000060  RETURN_VALUE
    # 000062  DUP_TOP
    # 000064  LOAD_GLOBAL 4 (KeyError)
    # 000066  JUMP_IF_NOT_EXC_MATCH 40 (to 80)
    # 000068  POP_TOP
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  LOAD_FAST 1 (mode)
    # 000078  RETURN_VALUE
    # 000080  RERAISE 0
