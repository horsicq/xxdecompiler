# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # implicit None continuation crosses an unproven protected branch
    ...
    # CPython 3.10, first line 5; 84 code bytes
    # 000000  LOAD_FAST 1 (value)
    # 000002  POP_JUMP_IF_FALSE 36 (to 72)
    # 000004  LOAD_FAST 0 (manager)
    # 000006  SETUP_WITH 12 (to 32)
    # 000008  POP_TOP
    # 000010  LOAD_GLOBAL 0 (use)
    # 000012  LOAD_FAST 1 (value)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  LOAD_CONST 0 (None)
    # 000022  DUP_TOP
    # 000024  DUP_TOP
    # 000026  CALL_FUNCTION 3
    # 000028  POP_TOP
    # 000030  JUMP_FORWARD 8 (to 48)
    # 000032  WITH_EXCEPT_START
    # 000034  POP_JUMP_IF_TRUE 19 (to 38)
    # 000036  RERAISE 1
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  POP_EXCEPT
    # 000046  POP_TOP
    # 000048  LOAD_GLOBAL 1 (finish)
    # 000050  LOAD_FAST 1 (value)
    # 000052  CALL_FUNCTION 1
    # 000054  POP_JUMP_IF_FALSE 34 (to 68)
    # 000056  LOAD_GLOBAL 2 (other)
    # 000058  LOAD_FAST 1 (value)
    # 000060  CALL_FUNCTION 1
    # 000062  POP_TOP
    # 000064  LOAD_CONST 0 (None)
    # 000066  RETURN_VALUE
    # 000068  LOAD_CONST 0 (None)
    # 000070  RETURN_VALUE
    # 000072  LOAD_GLOBAL 2 (other)
    # 000074  LOAD_FAST 1 (value)
    # 000076  CALL_FUNCTION 1
    # 000078  POP_TOP
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
