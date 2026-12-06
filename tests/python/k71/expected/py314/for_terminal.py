# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_result(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 3; 82 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 14 (to 38)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST_BORROW 1 (action)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST_BORROW 2 (item)
    # 000020  CALL 1
    # 000028  STORE_FAST 3 (value)
    # 000030  LOAD_FAST_BORROW 3 (value)
    # 000032  SWAP 2
    # 000034  POP_TOP
    # 000036  RETURN_VALUE
    # 000038  END_FOR
    # 000040  POP_ITER
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
    # 000046  PUSH_EXC_INFO
    # 000048  LOAD_GLOBAL 0 (LookupError)
    # 000058  CHECK_EXC_MATCH
    # 000060  POP_JUMP_IF_FALSE 5 (to 74)
    # 000064  NOT_TAKEN
    # 000066  POP_TOP
    # 000068  POP_EXCEPT
    # 000070  JUMP_BACKWARD 34 (to 6)
    # 000074  RERAISE 0
    # 000076  COPY 3
    # 000078  POP_EXCEPT
    # 000080  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 87 08 17 02 97 0b 26 05 a5 01 26 05
