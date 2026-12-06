# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_success(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.14, first line 3; 84 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 0 (None)
    # 000004  STORE_FAST 2 (result)
    # 000006  LOAD_FAST_BORROW 0 (items)
    # 000008  GET_ITER
    # 000010  FOR_ITER 13 (to 40)
    # 000014  STORE_FAST 3 (item)
    # 000016  NOP
    # 000018  LOAD_FAST_BORROW 1 (action)
    # 000020  PUSH_NULL
    # 000022  LOAD_FAST_BORROW 3 (item)
    # 000024  CALL 1
    # 000032  STORE_FAST 2 (result)
    # 000034  POP_TOP
    # 000036  LOAD_FAST_BORROW 2 (result)
    # 000038  RETURN_VALUE
    # 000040  END_FOR
    # 000042  POP_ITER
    # 000044  LOAD_FAST_BORROW 2 (result)
    # 000046  RETURN_VALUE
    # 000048  PUSH_EXC_INFO
    # 000050  LOAD_GLOBAL 0 (LookupError)
    # 000060  CHECK_EXC_MATCH
    # 000062  POP_JUMP_IF_FALSE 5 (to 76)
    # 000066  NOT_TAKEN
    # 000068  POP_TOP
    # 000070  POP_EXCEPT
    # 000072  JUMP_BACKWARD 33 (to 10)
    # 000076  RERAISE 0
    # 000078  COPY 3
    # 000080  POP_EXCEPT
    # 000082  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 89 08 18 02 98 0b 27 05 a6 01 27 05
