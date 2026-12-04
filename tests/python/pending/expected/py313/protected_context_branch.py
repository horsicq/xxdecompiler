# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, values, enabled):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.13, first line 5; 242 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (enabled)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 68 (to 152)
    # 000016  NOP
    # 000018  LOAD_FAST 0 (manager)
    # 000020  POP_JUMP_IF_NONE 43 (to 110)
    # 000024  LOAD_FAST 0 (manager)
    # 000026  BEFORE_WITH
    # 000028  POP_TOP
    # 000030  LOAD_FAST 1 (values)
    # 000032  GET_ITER
    # 000034  FOR_ITER 14 (to 66)
    # 000038  STORE_FAST 3 (value)
    # 000040  LOAD_GLOBAL 1 (use + NULL)
    # 000050  LOAD_FAST 3 (value)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 16 (to 34)
    # 000066  END_FOR
    # 000068  POP_TOP
    # 000070  LOAD_GLOBAL 3 (finish + NULL)
    # 000080  LOAD_FAST 1 (values)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  LOAD_CONST 0 (None)
    # 000094  LOAD_CONST 0 (None)
    # 000096  LOAD_CONST 0 (None)
    # 000098  CALL 2
    # 000106  POP_TOP
    # 000108  RETURN_CONST 0 (None)
    # 000110  LOAD_FAST 1 (values)
    # 000112  GET_ITER
    # 000114  FOR_ITER 14 (to 146)
    # 000118  STORE_FAST 3 (value)
    # 000120  LOAD_GLOBAL 1 (use + NULL)
    # 000130  LOAD_FAST 3 (value)
    # 000132  CALL 1
    # 000140  POP_TOP
    # 000142  JUMP_BACKWARD 16 (to 114)
    # 000146  END_FOR
    # 000148  POP_TOP
    # 000150  RETURN_CONST 0 (None)
    # 000152  RETURN_CONST 0 (None)
    # 000154  PUSH_EXC_INFO
    # 000156  WITH_EXCEPT_START
    # 000158  TO_BOOL
    # 000166  POP_JUMP_IF_TRUE 1 (to 172)
    # 000170  RERAISE 2
    # 000172  POP_TOP
    # 000174  POP_EXCEPT
    # 000176  POP_TOP
    # 000178  POP_TOP
    # 000180  RETURN_CONST 0 (None)
    # 000182  COPY 3
    # 000184  POP_EXCEPT
    # 000186  RERAISE 1
    # 000188  PUSH_EXC_INFO
    # 000190  LOAD_GLOBAL 4 (ValueError)
    # 000200  CHECK_EXC_MATCH
    # 000202  POP_JUMP_IF_FALSE 14 (to 234)
    # 000206  POP_TOP
    # 000208  LOAD_GLOBAL 7 (handle + NULL)
    # 000218  LOAD_FAST 1 (values)
    # 000220  CALL 1
    # 000228  POP_TOP
    # 000230  POP_EXCEPT
    # 000232  RETURN_CONST 0 (None)
    # 000234  RERAISE 0
    # 000236  COPY 3
    # 000238  POP_EXCEPT
    # 000240  RERAISE 1
    # exception table: 50 encoded bytes (validated)
    # exception bytes +0: 89 05 41 1e 00 8e 20 41 0d 03 ae 08 41 1e 00 b7
    # exception bytes +16: 14 41 1e 00 c1 0d 0a 41 1b 07 c1 17 03 41 1e 00
    # exception bytes +32: c1 1b 03 41 1e 00 c1 1e 15 41 36 03 c1 35 01 41
    # exception bytes +48: 36 03
