# INCOMPLETE Python module; marked fallback bodies are not recovered source
def converted_result(items, action, convert):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 3; 152 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 40 (to 90)
    # 000010  STORE_FAST 3 (item)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (action)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 3 (item)
    # 000020  CALL 1
    # 000028  STORE_FAST 4 (data)
    # 000030  LOAD_FAST_BORROW 4 (data)
    # 000032  TO_BOOL
    # 000040  POP_JUMP_IF_FALSE 10 (to 64)
    # 000044  NOT_TAKEN
    # 000046  LOAD_FAST_BORROW 2 (convert)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST_BORROW 4 (data)
    # 000052  CALL 1
    # 000060  STORE_FAST 5 (value)
    # 000062  JUMP_FORWARD 2 (to 68)
    # 000064  LOAD_CONST 0 (None)
    # 000066  STORE_FAST 5 (value)
    # 000068  LOAD_FAST_BORROW 5 (value)
    # 000070  POP_JUMP_IF_NOT_NONE 3 (to 80)
    # 000074  NOT_TAKEN
    # 000076  JUMP_BACKWARD 37 (to 6)
    # 000080  LOAD_FAST_BORROW_LOAD_FAST_BORROW 83 (value, item)
    # 000082  BUILD_TUPLE 2
    # 000084  SWAP 2
    # 000086  POP_TOP
    # 000088  RETURN_VALUE
    # 000090  END_FOR
    # 000092  POP_ITER
    # 000094  LOAD_GLOBAL 3 (ValueError + NULL)
    # 000104  LOAD_CONST 1 (no result)
    # 000106  CALL 1
    # 000114  RAISE_VARARGS 1
    # 000116  PUSH_EXC_INFO
    # 000118  LOAD_GLOBAL 0 (LookupError)
    # 000128  CHECK_EXC_MATCH
    # 000130  POP_JUMP_IF_FALSE 5 (to 144)
    # 000134  NOT_TAKEN
    # 000136  POP_TOP
    # 000138  POP_EXCEPT
    # 000140  JUMP_BACKWARD 69 (to 6)
    # 000144  RERAISE 0
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 87 08 3a 02 ba 0b 41 09 05 c1 08 01 41 09 05
