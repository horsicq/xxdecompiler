# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # implicit None continuation crosses an unproven protected branch
    ...
    # CPython 3.12, first line 5; 146 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (value)
    # 000004  POP_JUMP_IF_FALSE 46 (to 98)
    # 000006  LOAD_FAST 0 (manager)
    # 000008  BEFORE_WITH
    # 000010  POP_TOP
    # 000012  LOAD_GLOBAL 1 (NULL + use)
    # 000022  LOAD_FAST 1 (value)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  LOAD_CONST 0 (None)
    # 000036  LOAD_CONST 0 (None)
    # 000038  LOAD_CONST 0 (None)
    # 000040  CALL 2
    # 000048  POP_TOP
    # 000050  LOAD_GLOBAL 3 (NULL + finish)
    # 000060  LOAD_FAST 1 (value)
    # 000062  CALL 1
    # 000070  POP_JUMP_IF_FALSE 12 (to 96)
    # 000072  LOAD_GLOBAL 5 (NULL + other)
    # 000082  LOAD_FAST 1 (value)
    # 000084  CALL 1
    # 000092  POP_TOP
    # 000094  RETURN_CONST 0 (None)
    # 000096  RETURN_CONST 0 (None)
    # 000098  LOAD_GLOBAL 5 (NULL + other)
    # 000108  LOAD_FAST 1 (value)
    # 000110  CALL 1
    # 000118  POP_TOP
    # 000120  RETURN_CONST 0 (None)
    # 000122  PUSH_EXC_INFO
    # 000124  WITH_EXCEPT_START
    # 000126  POP_JUMP_IF_TRUE 1 (to 130)
    # 000128  RERAISE 2
    # 000130  POP_TOP
    # 000132  POP_EXCEPT
    # 000134  POP_TOP
    # 000136  POP_TOP
    # 000138  JUMP_BACKWARD 45 (to 50)
    # 000140  COPY 3
    # 000142  POP_EXCEPT
    # 000144  RERAISE 1
    # exception table: 9 encoded bytes (validated)
    # exception bytes +0: 85 0c 3d 03 bd 05 41 06 07
