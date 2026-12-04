# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, values, enabled):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy branched context exit shares a cloned terminal continuation with an enclosing try
    ...
    # CPython 3.10, first line 5; 144 code bytes
    # 000000  LOAD_FAST 2 (enabled)
    # 000002  POP_JUMP_IF_FALSE 70 (to 140)
    # 000004  SETUP_FINALLY 53 (to 112)
    # 000006  LOAD_FAST 0 (manager)
    # 000008  LOAD_CONST 0 (None)
    # 000010  IS_OP 1
    # 000012  POP_JUMP_IF_FALSE 44 (to 88)
    # 000014  LOAD_FAST 0 (manager)
    # 000016  SETUP_WITH 21 (to 60)
    # 000018  POP_TOP
    # 000020  LOAD_FAST 1 (values)
    # 000022  GET_ITER
    # 000024  FOR_ITER 6 (to 38)
    # 000026  STORE_FAST 3 (value)
    # 000028  LOAD_GLOBAL 0 (use)
    # 000030  LOAD_FAST 3 (value)
    # 000032  CALL_FUNCTION 1
    # 000034  POP_TOP
    # 000036  JUMP_ABSOLUTE 12 (to 24)
    # 000038  LOAD_GLOBAL 1 (finish)
    # 000040  LOAD_FAST 1 (values)
    # 000042  CALL_FUNCTION 1
    # 000044  POP_TOP
    # 000046  POP_BLOCK
    # 000048  LOAD_CONST 0 (None)
    # 000050  DUP_TOP
    # 000052  DUP_TOP
    # 000054  CALL_FUNCTION 3
    # 000056  POP_TOP
    # 000058  JUMP_FORWARD 11 (to 82)
    # 000060  WITH_EXCEPT_START
    # 000062  POP_JUMP_IF_TRUE 33 (to 66)
    # 000064  RERAISE 1
    # 000066  POP_TOP
    # 000068  POP_TOP
    # 000070  POP_TOP
    # 000072  POP_EXCEPT
    # 000074  POP_TOP
    # 000076  POP_BLOCK
    # 000078  LOAD_CONST 0 (None)
    # 000080  RETURN_VALUE
    # 000082  POP_BLOCK
    # 000084  LOAD_CONST 0 (None)
    # 000086  RETURN_VALUE
    # 000088  LOAD_FAST 1 (values)
    # 000090  GET_ITER
    # 000092  FOR_ITER 6 (to 106)
    # 000094  STORE_FAST 3 (value)
    # 000096  LOAD_GLOBAL 0 (use)
    # 000098  LOAD_FAST 3 (value)
    # 000100  CALL_FUNCTION 1
    # 000102  POP_TOP
    # 000104  JUMP_ABSOLUTE 46 (to 92)
    # 000106  POP_BLOCK
    # 000108  LOAD_CONST 0 (None)
    # 000110  RETURN_VALUE
    # 000112  DUP_TOP
    # 000114  LOAD_GLOBAL 2 (ValueError)
    # 000116  JUMP_IF_NOT_EXC_MATCH 69 (to 138)
    # 000118  POP_TOP
    # 000120  POP_TOP
    # 000122  POP_TOP
    # 000124  LOAD_GLOBAL 3 (handle)
    # 000126  LOAD_FAST 1 (values)
    # 000128  CALL_FUNCTION 1
    # 000130  POP_TOP
    # 000132  POP_EXCEPT
    # 000134  LOAD_CONST 0 (None)
    # 000136  RETURN_VALUE
    # 000138  RERAISE 0
    # 000140  LOAD_CONST 0 (None)
    # 000142  RETURN_VALUE
