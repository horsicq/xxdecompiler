# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dispatch(codes, one, two):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.11, first line 6; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 38 (to 84)
    # 000008  STORE_FAST 3 (code)
    # 000010  LOAD_FAST 3 (code)
    # 000012  COPY 1
    # 000014  LOAD_CONST 1 (1)
    # 000016  COMPARE_OP 2 (==)
    # 000022  POP_JUMP_FORWARD_IF_FALSE 13 (to 50)
    # 000024  POP_TOP
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 1 (one)
    # 000030  LOAD_FAST 3 (code)
    # 000032  PRECALL 1
    # 000036  CALL 1
    # 000046  POP_TOP
    # 000048  JUMP_FORWARD 16 (to 82)
    # 000050  LOAD_CONST 2 (2)
    # 000052  COMPARE_OP 2 (==)
    # 000058  POP_JUMP_FORWARD_IF_FALSE 11 (to 82)
    # 000060  PUSH_NULL
    # 000062  LOAD_FAST 2 (two)
    # 000064  LOAD_FAST 3 (code)
    # 000066  PRECALL 1
    # 000070  CALL 1
    # 000080  POP_TOP
    # 000082  JUMP_BACKWARD 39 (to 6)
    # 000084  LOAD_CONST 0 (None)
    # 000086  RETURN_VALUE
def dispatch_open(codes, one, two):
    for code in codes:
        match code:
            case 1:
                one(code)
                continue
            case 2:
                two(code)
                continue
            case _: continue
    return None
def dispatch_skip(codes, one, two):
    for code in codes:
        match code:
            case 1:
                one(code)
                continue
            case 2:
                two(code)
        one(None)
    return None
def dispatch_guard(codes, one, two):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.11, first line 36; 116 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 52 (to 112)
    # 000008  STORE_FAST 3 (code)
    # 000010  LOAD_FAST 3 (code)
    # 000012  POP_JUMP_FORWARD_IF_FALSE 37 (to 88)
    # 000014  LOAD_FAST 3 (code)
    # 000016  COPY 1
    # 000018  LOAD_CONST 1 (1)
    # 000020  COMPARE_OP 2 (==)
    # 000026  POP_JUMP_FORWARD_IF_FALSE 13 (to 54)
    # 000028  POP_TOP
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 1 (one)
    # 000034  LOAD_FAST 3 (code)
    # 000036  PRECALL 1
    # 000040  CALL 1
    # 000050  POP_TOP
    # 000052  JUMP_FORWARD 16 (to 86)
    # 000054  LOAD_CONST 2 (2)
    # 000056  COMPARE_OP 2 (==)
    # 000062  POP_JUMP_FORWARD_IF_FALSE 11 (to 86)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST 2 (two)
    # 000068  LOAD_FAST 3 (code)
    # 000070  PRECALL 1
    # 000074  CALL 1
    # 000084  POP_TOP
    # 000086  JUMP_BACKWARD 41 (to 6)
    # 000088  PUSH_NULL
    # 000090  LOAD_FAST 2 (two)
    # 000092  LOAD_FAST 3 (code)
    # 000094  PRECALL 1
    # 000098  CALL 1
    # 000108  POP_TOP
    # 000110  JUMP_BACKWARD 53 (to 6)
    # 000112  LOAD_CONST 0 (None)
    # 000114  RETURN_VALUE
