# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 5; 90 code bytes
    # 000000  SETUP_FINALLY 22 (to 46)
    # 000002  SETUP_FINALLY 6 (to 16)
    # 000004  LOAD_GLOBAL 0 (fast)
    # 000006  LOAD_FAST 0 (value)
    # 000008  CALL_FUNCTION 1
    # 000010  POP_BLOCK
    # 000012  POP_BLOCK
    # 000014  RETURN_VALUE
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 1 (KeyError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 20 (to 40)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_GLOBAL 2 (slow)
    # 000030  LOAD_FAST 0 (value)
    # 000032  CALL_FUNCTION 1
    # 000034  STORE_FAST 1 (token)
    # 000036  POP_EXCEPT
    # 000038  JUMP_FORWARD 1 (to 42)
    # 000040  RERAISE 0
    # 000042  POP_BLOCK
    # 000044  JUMP_FORWARD 14 (to 74)
    # 000046  DUP_TOP
    # 000048  LOAD_GLOBAL 3 (ValueError)
    # 000050  JUMP_IF_NOT_EXC_MATCH 36 (to 72)
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  POP_TOP
    # 000058  LOAD_GLOBAL 4 (report)
    # 000060  LOAD_FAST 0 (value)
    # 000062  CALL_FUNCTION 1
    # 000064  POP_TOP
    # 000066  POP_EXCEPT
    # 000068  LOAD_FAST 0 (value)
    # 000070  RETURN_VALUE
    # 000072  RERAISE 0
    # 000074  LOAD_FAST 1 (token)
    # 000076  POP_JUMP_IF_FALSE 43 (to 86)
    # 000078  LOAD_GLOBAL 5 (commit)
    # 000080  LOAD_FAST 1 (token)
    # 000082  CALL_FUNCTION 1
    # 000084  POP_TOP
    # 000086  LOAD_FAST 0 (value)
    # 000088  RETURN_VALUE
