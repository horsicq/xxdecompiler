# INCOMPLETE Python module; marked fallback bodies are not recovered source
def nested_exit(read, emit):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # infinite-loop exit orientation needs an edge proof
    ...
    # CPython 3.11, first line 3; 130 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 0 (read)
    # 000008  PRECALL 0
    # 000012  CALL 0
    # 000022  STORE_FAST 2 (token)
    # 000024  LOAD_FAST 2 (token)
    # 000026  POP_JUMP_FORWARD_IF_FALSE 45 (to 118)
    # 000028  NOP
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 0 (read)
    # 000034  PRECALL 0
    # 000038  CALL 0
    # 000048  STORE_FAST 2 (token)
    # 000050  LOAD_FAST 2 (token)
    # 000052  LOAD_CONST 2 (7)
    # 000054  COMPARE_OP 2 (==)
    # 000060  POP_JUMP_FORWARD_IF_FALSE 12 (to 86)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST 1 (emit)
    # 000066  LOAD_FAST 2 (token)
    # 000068  PRECALL 1
    # 000072  CALL 1
    # 000082  POP_TOP
    # 000084  JUMP_FORWARD 15 (to 116)
    # 000086  LOAD_FAST 2 (token)
    # 000088  POP_JUMP_FORWARD_IF_TRUE 12 (to 114)
    # 000090  PUSH_NULL
    # 000092  LOAD_FAST 1 (emit)
    # 000094  LOAD_CONST 0 (None)
    # 000096  PRECALL 1
    # 000100  CALL 1
    # 000110  POP_TOP
    # 000112  JUMP_FORWARD 1 (to 116)
    # 000114  JUMP_BACKWARD 43 (to 30)
    # 000116  JUMP_FORWARD 3 (to 124)
    # 000118  LOAD_FAST 2 (token)
    # 000120  POP_JUMP_FORWARD_IF_TRUE 1 (to 124)
    # 000122  JUMP_FORWARD 1 (to 126)
    # 000124  JUMP_BACKWARD 61 (to 4)
    # 000126  LOAD_FAST 2 (token)
    # 000128  RETURN_VALUE
