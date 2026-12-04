# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context-manager branch has line-dependent exception-table gaps
    ...
    # CPython 3.11, first line 5; 188 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 88 (to 184)
    # 000008  STORE_FAST 2 (value)
    # 000010  NOP
    # 000012  LOAD_FAST 1 (manager)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_GLOBAL 1 (NULL + skip)
    # 000030  LOAD_FAST 2 (value)
    # 000032  PRECALL 1
    # 000036  CALL 1
    # 000046  POP_JUMP_FORWARD_IF_FALSE 13 (to 74)
    # 000048  NOP
    # 000050  LOAD_CONST 0 (None)
    # 000052  LOAD_CONST 0 (None)
    # 000054  LOAD_CONST 0 (None)
    # 000056  PRECALL 2
    # 000060  CALL 2
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 34 (to 6)
    # 000074  LOAD_GLOBAL 3 (NULL + use)
    # 000086  LOAD_FAST 2 (value)
    # 000088  PRECALL 1
    # 000092  CALL 1
    # 000102  POP_TOP
    # 000104  LOAD_CONST 0 (None)
    # 000106  LOAD_CONST 0 (None)
    # 000108  LOAD_CONST 0 (None)
    # 000110  PRECALL 2
    # 000114  CALL 2
    # 000124  POP_TOP
    # 000126  JUMP_FORWARD 11 (to 150)
    # 000128  PUSH_EXC_INFO
    # 000130  WITH_EXCEPT_START
    # 000132  POP_JUMP_FORWARD_IF_TRUE 4 (to 142)
    # 000134  RERAISE 2
    # 000136  COPY 3
    # 000138  POP_EXCEPT
    # 000140  RERAISE 1
    # 000142  POP_TOP
    # 000144  POP_EXCEPT
    # 000146  POP_TOP
    # 000148  POP_TOP
    # 000150  JUMP_BACKWARD 73 (to 6)
    # 000152  PUSH_EXC_INFO
    # 000154  LOAD_GLOBAL 4 (ValueError)
    # 000166  CHECK_EXC_MATCH
    # 000168  POP_JUMP_FORWARD_IF_FALSE 3 (to 176)
    # 000170  POP_TOP
    # 000172  POP_EXCEPT
    # 000174  JUMP_BACKWARD 85 (to 6)
    # 000176  RERAISE 0
    # 000178  COPY 3
    # 000180  POP_EXCEPT
    # 000182  RERAISE 1
    # 000184  LOAD_FAST 0 (values)
    # 000186  RETURN_VALUE
    # exception table: 61 encoded bytes (validated)
    # exception bytes +0: 86 02 41 0c 02 88 11 41 00 05 99 0b 41 0c 02 a5
    # exception bytes +16: 0f 41 00 05 b4 0c 41 0c 02 c1 00 04 41 04 09 c1
    # exception bytes +32: 04 03 41 0c 02 c1 07 01 41 04 09 c1 08 03 41 0c
    # exception bytes +48: 02 c1 0c 0a 41 19 05 c1 18 01 41 19 05
