# INCOMPLETE Python module; marked fallback bodies are not recovered source
def nested_exit(read, emit):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.12, first line 3; 102 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 0 (read)
    # 000008  CALL 0
    # 000016  STORE_FAST 2 (token)
    # 000018  LOAD_FAST 2 (token)
    # 000020  POP_JUMP_IF_FALSE 34 (to 90)
    # 000022  NOP
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST 0 (read)
    # 000028  CALL 0
    # 000036  STORE_FAST 2 (token)
    # 000038  LOAD_FAST 2 (token)
    # 000040  LOAD_CONST 1 (7)
    # 000042  COMPARE_OP 40 (==)
    # 000046  POP_JUMP_IF_FALSE 9 (to 66)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST 1 (emit)
    # 000052  LOAD_FAST 2 (token)
    # 000054  CALL 1
    # 000062  POP_TOP
    # 000064  JUMP_FORWARD 17 (to 100)
    # 000066  LOAD_FAST 2 (token)
    # 000068  POP_JUMP_IF_TRUE 9 (to 88)
    # 000070  PUSH_NULL
    # 000072  LOAD_FAST 1 (emit)
    # 000074  LOAD_CONST 0 (None)
    # 000076  CALL 1
    # 000084  POP_TOP
    # 000086  JUMP_FORWARD 6 (to 100)
    # 000088  JUMP_BACKWARD 33 (to 24)
    # 000090  LOAD_FAST 2 (token)
    # 000092  POP_JUMP_IF_TRUE 3 (to 100)
    # 000094  NOP
    # 000096  LOAD_FAST 2 (token)
    # 000098  RETURN_VALUE
    # 000100  JUMP_BACKWARD 49 (to 4)
