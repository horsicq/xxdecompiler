# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.11, first line 5; 156 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (value)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 73 (to 152)
    # 000006  LOAD_FAST 0 (manager)
    # 000008  BEFORE_WITH
    # 000010  POP_TOP
    # 000012  LOAD_GLOBAL 1 (NULL + skip)
    # 000024  LOAD_FAST 1 (value)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_JUMP_FORWARD_IF_FALSE 13 (to 68)
    # 000042  NOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  PRECALL 2
    # 000054  CALL 2
    # 000064  POP_TOP
    # 000066  JUMP_BACKWARD 33 (to 2)
    # 000068  LOAD_GLOBAL 3 (NULL + use)
    # 000080  LOAD_FAST 1 (value)
    # 000082  PRECALL 1
    # 000086  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 0 (None)
    # 000100  LOAD_CONST 0 (None)
    # 000102  LOAD_CONST 0 (None)
    # 000104  PRECALL 2
    # 000108  CALL 2
    # 000118  POP_TOP
    # 000120  JUMP_FORWARD 11 (to 144)
    # 000122  PUSH_EXC_INFO
    # 000124  WITH_EXCEPT_START
    # 000126  POP_JUMP_FORWARD_IF_TRUE 4 (to 136)
    # 000128  RERAISE 2
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # 000136  POP_TOP
    # 000138  POP_EXCEPT
    # 000140  POP_TOP
    # 000142  POP_TOP
    # 000144  LOAD_FAST 1 (value)
    # 000146  POP_JUMP_BACKWARD_IF_TRUE 71 (to 6)
    # 000148  LOAD_CONST 0 (None)
    # 000150  RETURN_VALUE
    # 000152  LOAD_CONST 0 (None)
    # 000154  RETURN_VALUE
    # exception table: 19 encoded bytes (validated)
    # exception bytes +0: 85 11 3d 03 a2 0f 3d 03 bd 04 41 01 07 c1 04 01
    # exception bytes +16: 41 01 07
