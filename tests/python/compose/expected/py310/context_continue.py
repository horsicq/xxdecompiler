# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.10, first line 5; 106 code bytes
    # 000000  LOAD_FAST 0 (values)
    # 000002  GET_ITER
    # 000004  FOR_ITER 48 (to 102)
    # 000006  STORE_FAST 2 (value)
    # 000008  SETUP_FINALLY 37 (to 84)
    # 000010  LOAD_FAST 1 (manager)
    # 000012  SETUP_WITH 25 (to 64)
    # 000014  POP_TOP
    # 000016  LOAD_GLOBAL 0 (skip)
    # 000018  LOAD_FAST 2 (value)
    # 000020  CALL_FUNCTION 1
    # 000022  POP_JUMP_IF_FALSE 21 (to 42)
    # 000024  NOP
    # 000026  POP_BLOCK
    # 000028  LOAD_CONST 0 (None)
    # 000030  DUP_TOP
    # 000032  DUP_TOP
    # 000034  CALL_FUNCTION 3
    # 000036  POP_TOP
    # 000038  POP_BLOCK
    # 000040  JUMP_ABSOLUTE 2 (to 4)
    # 000042  LOAD_GLOBAL 1 (use)
    # 000044  LOAD_FAST 2 (value)
    # 000046  CALL_FUNCTION 1
    # 000048  POP_TOP
    # 000050  POP_BLOCK
    # 000052  LOAD_CONST 0 (None)
    # 000054  DUP_TOP
    # 000056  DUP_TOP
    # 000058  CALL_FUNCTION 3
    # 000060  POP_TOP
    # 000062  JUMP_FORWARD 8 (to 80)
    # 000064  WITH_EXCEPT_START
    # 000066  POP_JUMP_IF_TRUE 35 (to 70)
    # 000068  RERAISE 1
    # 000070  POP_TOP
    # 000072  POP_TOP
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  POP_TOP
    # 000080  POP_BLOCK
    # 000082  JUMP_ABSOLUTE 2 (to 4)
    # 000084  DUP_TOP
    # 000086  LOAD_GLOBAL 2 (ValueError)
    # 000088  JUMP_IF_NOT_EXC_MATCH 50 (to 100)
    # 000090  POP_TOP
    # 000092  POP_TOP
    # 000094  POP_TOP
    # 000096  POP_EXCEPT
    # 000098  JUMP_ABSOLUTE 2 (to 4)
    # 000100  RERAISE 0
    # 000102  LOAD_FAST 0 (values)
    # 000104  RETURN_VALUE
