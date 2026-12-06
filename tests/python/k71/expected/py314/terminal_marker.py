# INCOMPLETE Python module; marked fallback bodies are not recovered source
def marked_result(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 3; 114 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (action)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 2 (item)
    # 000020  CALL 1
    # 000028  STORE_FAST 3 (value)
    # 000030  LOAD_FAST 3 (value)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 11 (to 66)
    # 000044  NOT_TAKEN
    # 000046  LOAD_FAST 1 (action)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 3 (value)
    # 000052  CALL 1
    # 000060  SWAP 2
    # 000062  POP_TOP
    # 000064  RETURN_VALUE
    # 000066  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  POP_ITER
    # 000074  LOAD_CONST 0 (None)
    # 000076  RETURN_VALUE
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_GLOBAL 0 (LookupError)
    # 000090  CHECK_EXC_MATCH
    # 000092  POP_JUMP_IF_FALSE 5 (to 106)
    # 000096  NOT_TAKEN
    # 000098  POP_TOP
    # 000100  POP_EXCEPT
    # 000102  JUMP_BACKWARD 50 (to 6)
    # 000106  RERAISE 0
    # 000108  COPY 3
    # 000110  POP_EXCEPT
    # 000112  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 27 02 a7 0b 36 05 b5 01 36 05
