# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.13, first line 5; 170 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (value)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 59 (to 134)
    # 000016  LOAD_FAST 0 (manager)
    # 000018  BEFORE_WITH
    # 000020  POP_TOP
    # 000022  LOAD_GLOBAL 1 (skip + NULL)
    # 000032  LOAD_FAST 1 (value)
    # 000034  CALL 1
    # 000042  TO_BOOL
    # 000050  POP_JUMP_IF_FALSE 11 (to 76)
    # 000054  NOP
    # 000056  LOAD_CONST 0 (None)
    # 000058  LOAD_CONST 0 (None)
    # 000060  LOAD_CONST 0 (None)
    # 000062  CALL 2
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 37 (to 2)
    # 000076  LOAD_GLOBAL 3 (use + NULL)
    # 000086  LOAD_FAST 1 (value)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 0 (None)
    # 000100  LOAD_CONST 0 (None)
    # 000102  LOAD_CONST 0 (None)
    # 000104  CALL 2
    # 000112  POP_TOP
    # 000114  LOAD_FAST 1 (value)
    # 000116  TO_BOOL
    # 000124  POP_JUMP_IF_FALSE 2 (to 132)
    # 000128  JUMP_BACKWARD 58 (to 16)
    # 000132  RETURN_CONST 0 (None)
    # 000134  RETURN_CONST 0 (None)
    # 000136  PUSH_EXC_INFO
    # 000138  WITH_EXCEPT_START
    # 000140  TO_BOOL
    # 000148  POP_JUMP_IF_TRUE 1 (to 154)
    # 000152  RERAISE 2
    # 000154  POP_TOP
    # 000156  POP_EXCEPT
    # 000158  POP_TOP
    # 000160  POP_TOP
    # 000162  JUMP_BACKWARD_NO_INTERRUPT 25 (to 114)
    # 000164  COPY 3
    # 000166  POP_EXCEPT
    # 000168  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 8a 12 41 04 03 a6 0b 41 04 03 c1 04 0a 41 12 07
