# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_success(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 3; 78 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_CONST 0 (None)
    # 000004  STORE_FAST 2 (result)
    # 000006  LOAD_FAST 0 (items)
    # 000008  GET_ITER
    # 000010  FOR_ITER 31 (to 74)
    # 000012  STORE_FAST 3 (item)
    # 000014  NOP
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 1 (action)
    # 000020  LOAD_FAST 3 (item)
    # 000022  PRECALL 1
    # 000026  CALL 1
    # 000036  STORE_FAST 2 (result)
    # 000038  POP_TOP
    # 000040  JUMP_FORWARD 16 (to 74)
    # 000042  PUSH_EXC_INFO
    # 000044  LOAD_GLOBAL 0 (LookupError)
    # 000056  CHECK_EXC_MATCH
    # 000058  POP_JUMP_FORWARD_IF_FALSE 3 (to 66)
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  JUMP_BACKWARD 28 (to 10)
    # 000066  RERAISE 0
    # 000068  COPY 3
    # 000070  POP_EXCEPT
    # 000072  RERAISE 1
    # 000074  LOAD_FAST 2 (result)
    # 000076  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 88 0b 15 02 95 0a 22 05 a1 01 22 05
