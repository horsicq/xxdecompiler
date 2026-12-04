# INCOMPLETE Python module; marked fallback bodies are not recovered source
def nested_exit(read, emit):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.13, first line 3; 138 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (read)
    # 000006  PUSH_NULL
    # 000008  CALL 0
    # 000016  STORE_FAST 2 (token)
    # 000018  LOAD_FAST 2 (token)
    # 000020  TO_BOOL
    # 000028  POP_JUMP_IF_FALSE 41 (to 114)
    # 000032  NOP
    # 000034  LOAD_FAST 0 (read)
    # 000036  PUSH_NULL
    # 000038  CALL 0
    # 000046  STORE_FAST 2 (token)
    # 000048  LOAD_FAST 2 (token)
    # 000050  LOAD_CONST 1 (7)
    # 000052  COMPARE_OP 88 (bool(==))
    # 000056  POP_JUMP_IF_FALSE 9 (to 78)
    # 000060  LOAD_FAST 1 (emit)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 2 (token)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_FORWARD 28 (to 134)
    # 000078  LOAD_FAST 2 (token)
    # 000080  TO_BOOL
    # 000088  POP_JUMP_IF_TRUE 9 (to 110)
    # 000092  LOAD_FAST 1 (emit)
    # 000094  PUSH_NULL
    # 000096  LOAD_CONST 0 (None)
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  JUMP_FORWARD 12 (to 134)
    # 000110  JUMP_BACKWARD 40 (to 34)
    # 000114  LOAD_FAST 2 (token)
    # 000116  TO_BOOL
    # 000124  POP_JUMP_IF_TRUE 3 (to 134)
    # 000128  NOP
    # 000130  LOAD_FAST 2 (token)
    # 000132  RETURN_VALUE
    # 000134  JUMP_BACKWARD 67 (to 4)
