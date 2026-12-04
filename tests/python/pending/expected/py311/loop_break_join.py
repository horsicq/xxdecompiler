# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, values):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.11, first line 5; 130 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 59 (to 126)
    # 000008  STORE_FAST 2 (value)
    # 000010  LOAD_FAST 0 (manager)
    # 000012  BEFORE_WITH
    # 000014  POP_TOP
    # 000016  LOAD_FAST 2 (value)
    # 000018  POP_JUMP_FORWARD_IF_FALSE 14 (to 48)
    # 000020  NOP
    # 000022  LOAD_CONST 0 (None)
    # 000024  LOAD_CONST 0 (None)
    # 000026  LOAD_CONST 0 (None)
    # 000028  PRECALL 2
    # 000032  CALL 2
    # 000042  POP_TOP
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 39 (to 126)
    # 000048  LOAD_GLOBAL 1 (NULL + use)
    # 000060  LOAD_FAST 2 (value)
    # 000062  PRECALL 1
    # 000066  CALL 1
    # 000076  POP_TOP
    # 000078  LOAD_CONST 0 (None)
    # 000080  LOAD_CONST 0 (None)
    # 000082  LOAD_CONST 0 (None)
    # 000084  PRECALL 2
    # 000088  CALL 2
    # 000098  POP_TOP
    # 000100  JUMP_FORWARD 11 (to 124)
    # 000102  PUSH_EXC_INFO
    # 000104  WITH_EXCEPT_START
    # 000106  POP_JUMP_FORWARD_IF_TRUE 4 (to 116)
    # 000108  RERAISE 2
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  POP_TOP
    # 000122  POP_TOP
    # 000124  JUMP_BACKWARD 60 (to 6)
    # 000126  LOAD_FAST 1 (values)
    # 000128  RETURN_VALUE
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 87 04 33 05 98 0f 33 05 b3 04 37 09 ba 01 37 09
