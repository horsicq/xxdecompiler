# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # implicit None continuation crosses an unproven protected branch
    ...
    # CPython 3.11, first line 5; 190 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (value)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 75 (to 156)
    # 000006  LOAD_FAST 0 (manager)
    # 000008  BEFORE_WITH
    # 000010  POP_TOP
    # 000012  LOAD_GLOBAL 1 (NULL + use)
    # 000024  LOAD_FAST 1 (value)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_TOP
    # 000042  LOAD_CONST 0 (None)
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  PRECALL 2
    # 000052  CALL 2
    # 000062  POP_TOP
    # 000064  JUMP_FORWARD 11 (to 88)
    # 000066  PUSH_EXC_INFO
    # 000068  WITH_EXCEPT_START
    # 000070  POP_JUMP_FORWARD_IF_TRUE 4 (to 80)
    # 000072  RERAISE 2
    # 000074  COPY 3
    # 000076  POP_EXCEPT
    # 000078  RERAISE 1
    # 000080  POP_TOP
    # 000082  POP_EXCEPT
    # 000084  POP_TOP
    # 000086  POP_TOP
    # 000088  LOAD_GLOBAL 3 (NULL + finish)
    # 000100  LOAD_FAST 1 (value)
    # 000102  PRECALL 1
    # 000106  CALL 1
    # 000116  POP_JUMP_FORWARD_IF_FALSE 17 (to 152)
    # 000118  LOAD_GLOBAL 5 (NULL + other)
    # 000130  LOAD_FAST 1 (value)
    # 000132  PRECALL 1
    # 000136  CALL 1
    # 000146  POP_TOP
    # 000148  LOAD_CONST 0 (None)
    # 000150  RETURN_VALUE
    # 000152  LOAD_CONST 0 (None)
    # 000154  RETURN_VALUE
    # 000156  LOAD_GLOBAL 5 (NULL + other)
    # 000168  LOAD_FAST 1 (value)
    # 000170  PRECALL 1
    # 000174  CALL 1
    # 000184  POP_TOP
    # 000186  LOAD_CONST 0 (None)
    # 000188  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 85 10 21 03 a1 04 25 07 a8 01 25 07
