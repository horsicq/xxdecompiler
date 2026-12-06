# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_ready(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 3; 102 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 24 (to 58)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (action)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 2 (item)
    # 000020  CALL 1
    # 000028  STORE_FAST 3 (value)
    # 000030  LOAD_FAST 3 (value)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_TRUE 3 (to 50)
    # 000044  NOT_TAKEN
    # 000046  JUMP_BACKWARD 22 (to 6)
    # 000050  LOAD_FAST 3 (value)
    # 000052  SWAP 2
    # 000054  POP_TOP
    # 000056  RETURN_VALUE
    # 000058  END_FOR
    # 000060  POP_ITER
    # 000062  LOAD_CONST 0 (None)
    # 000064  RETURN_VALUE
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_GLOBAL 0 (LookupError)
    # 000078  CHECK_EXC_MATCH
    # 000080  POP_JUMP_IF_FALSE 5 (to 94)
    # 000084  NOT_TAKEN
    # 000086  POP_TOP
    # 000088  POP_EXCEPT
    # 000090  JUMP_BACKWARD 44 (to 6)
    # 000094  RERAISE 0
    # 000096  COPY 3
    # 000098  POP_EXCEPT
    # 000100  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 21 02 a1 0b 30 05 af 01 30 05
