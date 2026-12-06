# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_result(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 3; 80 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 34 (to 76)
    # 000008  STORE_FAST 2 (item)
    # 000010  NOP
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 1 (action)
    # 000016  LOAD_FAST 2 (item)
    # 000018  PRECALL 1
    # 000022  CALL 1
    # 000032  STORE_FAST 3 (value)
    # 000034  JUMP_FORWARD 16 (to 68)
    # 000036  PUSH_EXC_INFO
    # 000038  LOAD_GLOBAL 0 (LookupError)
    # 000050  CHECK_EXC_MATCH
    # 000052  POP_JUMP_FORWARD_IF_FALSE 3 (to 60)
    # 000054  POP_TOP
    # 000056  POP_EXCEPT
    # 000058  JUMP_BACKWARD 27 (to 6)
    # 000060  RERAISE 0
    # 000062  COPY 3
    # 000064  POP_EXCEPT
    # 000066  RERAISE 1
    # 000068  LOAD_FAST 3 (value)
    # 000070  SWAP 2
    # 000072  POP_TOP
    # 000074  RETURN_VALUE
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 0b 12 02 92 0a 1f 05 9e 01 1f 05
