# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(values, manager):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # context manager acquisition, suppression or cleanup copies are not proven
    ...
    # CPython 3.13, first line 5; 194 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (values)
    # 000004  GET_ITER
    # 000006  FOR_ITER 53 (to 116)
    # 000010  STORE_FAST 2 (value)
    # 000012  NOP
    # 000014  LOAD_FAST 1 (manager)
    # 000016  BEFORE_WITH
    # 000018  POP_TOP
    # 000020  LOAD_GLOBAL 1 (skip + NULL)
    # 000030  LOAD_FAST 2 (value)
    # 000032  CALL 1
    # 000040  TO_BOOL
    # 000048  POP_JUMP_IF_FALSE 11 (to 74)
    # 000052  NOP
    # 000054  LOAD_CONST 0 (None)
    # 000056  LOAD_CONST 0 (None)
    # 000058  LOAD_CONST 0 (None)
    # 000060  CALL 2
    # 000068  POP_TOP
    # 000070  JUMP_BACKWARD 34 (to 6)
    # 000074  LOAD_GLOBAL 3 (use + NULL)
    # 000084  LOAD_FAST 2 (value)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  LOAD_CONST 0 (None)
    # 000098  LOAD_CONST 0 (None)
    # 000100  LOAD_CONST 0 (None)
    # 000102  CALL 2
    # 000110  POP_TOP
    # 000112  JUMP_BACKWARD 55 (to 6)
    # 000116  END_FOR
    # 000118  POP_TOP
    # 000120  LOAD_FAST 0 (values)
    # 000122  RETURN_VALUE
    # 000124  PUSH_EXC_INFO
    # 000126  WITH_EXCEPT_START
    # 000128  TO_BOOL
    # 000136  POP_JUMP_IF_TRUE 1 (to 142)
    # 000140  RERAISE 2
    # 000142  POP_TOP
    # 000144  POP_EXCEPT
    # 000146  POP_TOP
    # 000148  POP_TOP
    # 000150  JUMP_BACKWARD 74 (to 6)
    # 000154  COPY 3
    # 000156  POP_EXCEPT
    # 000158  RERAISE 1
    # 000160  PUSH_EXC_INFO
    # 000162  LOAD_GLOBAL 4 (ValueError)
    # 000172  CHECK_EXC_MATCH
    # 000174  POP_JUMP_IF_FALSE 4 (to 186)
    # 000178  POP_TOP
    # 000180  POP_EXCEPT
    # 000182  JUMP_BACKWARD 90 (to 6)
    # 000186  RERAISE 0
    # 000188  COPY 3
    # 000190  POP_EXCEPT
    # 000192  RERAISE 1
    # exception table: 52 encoded bytes (validated)
    # exception bytes +0: 87 02 41 10 02 89 12 3e 05 9b 08 41 10 02 a5 0b
    # exception bytes +16: 3e 05 b0 08 41 10 02 be 0a 41 0d 09 c1 08 03 41
    # exception bytes +32: 10 02 c1 0d 03 41 10 02 c1 10 0a 41 1e 05 c1 1d
    # exception bytes +48: 01 41 1e 05
