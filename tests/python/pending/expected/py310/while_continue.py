# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.10, first line 5; 84 code bytes
    # 000000  LOAD_FAST 1 (value)
    # 000002  POP_JUMP_IF_FALSE 40 (to 80)
    # 000004  LOAD_FAST 0 (manager)
    # 000006  SETUP_WITH 24 (to 56)
    # 000008  POP_TOP
    # 000010  LOAD_GLOBAL 0 (skip)
    # 000012  LOAD_FAST 1 (value)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_JUMP_IF_FALSE 17 (to 34)
    # 000018  NOP
    # 000020  POP_BLOCK
    # 000022  LOAD_CONST 0 (None)
    # 000024  DUP_TOP
    # 000026  DUP_TOP
    # 000028  CALL_FUNCTION 3
    # 000030  POP_TOP
    # 000032  JUMP_ABSOLUTE 0 (to 0)
    # 000034  LOAD_GLOBAL 1 (use)
    # 000036  LOAD_FAST 1 (value)
    # 000038  CALL_FUNCTION 1
    # 000040  POP_TOP
    # 000042  POP_BLOCK
    # 000044  LOAD_CONST 0 (None)
    # 000046  DUP_TOP
    # 000048  DUP_TOP
    # 000050  CALL_FUNCTION 3
    # 000052  POP_TOP
    # 000054  JUMP_FORWARD 8 (to 72)
    # 000056  WITH_EXCEPT_START
    # 000058  POP_JUMP_IF_TRUE 31 (to 62)
    # 000060  RERAISE 1
    # 000062  POP_TOP
    # 000064  POP_TOP
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  POP_TOP
    # 000072  LOAD_FAST 1 (value)
    # 000074  POP_JUMP_IF_TRUE 2 (to 4)
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # 000080  LOAD_CONST 0 (None)
    # 000082  RETURN_VALUE
