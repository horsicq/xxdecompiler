# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.12, first line 5; 162 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 46 (to 102)
    # 000010  STORE_FAST 2 (value)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (manager)
    # 000016  BEFORE_WITH
    # 000018  POP_TOP
    # 000020  LOAD_GLOBAL 1 (NULL + skip)
    # 000030  LOAD_FAST 2 (value)
    # 000032  CALL 1
    # 000040  POP_JUMP_IF_FALSE 10 (to 62)
    # 000042  NOP
    # 000044  LOAD_CONST 0 (None)
    # 000046  LOAD_CONST 0 (None)
    # 000048  LOAD_CONST 0 (None)
    # 000050  CALL 2
    # 000058  POP_TOP
    # 000060  JUMP_BACKWARD 28 (to 6)
    # 000062  LOAD_GLOBAL 3 (NULL + use)
    # 000072  LOAD_FAST 2 (value)
    # 000074  CALL 1
    # 000082  POP_TOP
    # 000084  LOAD_CONST 0 (None)
    # 000086  LOAD_CONST 0 (None)
    # 000088  LOAD_CONST 0 (None)
    # 000090  CALL 2
    # 000098  POP_TOP
    # 000100  JUMP_BACKWARD 48 (to 6)
    # 000102  END_FOR
    # 000104  LOAD_FAST 0 (values)
    # 000106  RETURN_VALUE
    # 000108  PUSH_EXC_INFO
    # 000110  WITH_EXCEPT_START
    # 000112  POP_JUMP_IF_TRUE 1 (to 116)
    # 000114  RERAISE 2
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  POP_TOP
    # 000122  POP_TOP
    # 000124  JUMP_BACKWARD 13 (to 100)
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # 000132  PUSH_EXC_INFO
    # 000134  LOAD_GLOBAL 4 (ValueError)
    # 000144  CHECK_EXC_MATCH
    # 000146  POP_JUMP_IF_FALSE 3 (to 154)
    # 000148  POP_TOP
    # 000150  POP_EXCEPT
    # 000152  JUMP_BACKWARD 74 (to 6)
    # 000154  RERAISE 0
    # 000156  COPY 3
    # 000158  POP_EXCEPT
    # 000160  RERAISE 1
    # exception table: 44 encoded bytes (validated)
    # exception bytes +0: 87 02 41 02 02 89 0d 36 05 96 08 41 02 02 9f 0b
    # exception bytes +16: 36 05 aa 08 41 02 02 b6 05 3f 09 bb 07 41 02 02
    # exception bytes +32: c1 02 09 41 0e 05 c1 0d 01 41 0e 05
