# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.12, first line 5; 126 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (value)
    # 000004  POP_JUMP_IF_FALSE 47 (to 100)
    # 000006  LOAD_FAST 0 (manager)
    # 000008  BEFORE_WITH
    # 000010  POP_TOP
    # 000012  LOAD_GLOBAL 1 (NULL + skip)
    # 000022  LOAD_FAST 1 (value)
    # 000024  CALL 1
    # 000032  POP_JUMP_IF_FALSE 10 (to 54)
    # 000034  NOP
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  LOAD_CONST 0 (None)
    # 000042  CALL 2
    # 000050  POP_TOP
    # 000052  JUMP_BACKWARD 26 (to 2)
    # 000054  LOAD_GLOBAL 3 (NULL + use)
    # 000064  LOAD_FAST 1 (value)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  LOAD_CONST 0 (None)
    # 000078  LOAD_CONST 0 (None)
    # 000080  LOAD_CONST 0 (None)
    # 000082  CALL 2
    # 000090  POP_TOP
    # 000092  LOAD_FAST 1 (value)
    # 000094  POP_JUMP_IF_FALSE 1 (to 98)
    # 000096  JUMP_BACKWARD 46 (to 6)
    # 000098  RETURN_CONST 0 (None)
    # 000100  RETURN_CONST 0 (None)
    # 000102  PUSH_EXC_INFO
    # 000104  WITH_EXCEPT_START
    # 000106  POP_JUMP_IF_TRUE 1 (to 110)
    # 000108  RERAISE 2
    # 000110  POP_TOP
    # 000112  POP_EXCEPT
    # 000114  POP_TOP
    # 000116  POP_TOP
    # 000118  JUMP_BACKWARD 14 (to 92)
    # 000120  COPY 3
    # 000122  POP_EXCEPT
    # 000124  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 85 0d 33 03 9b 0b 33 03 b3 05 3c 07
