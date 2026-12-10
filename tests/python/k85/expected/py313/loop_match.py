# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dispatch(codes, one, two):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.13, first line 6; 82 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 33 (to 76)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 10 (to 46)
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (one)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (code)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_FORWARD 13 (to 72)
    # 000046  LOAD_CONST 2 (2)
    # 000048  COMPARE_OP 88 (bool(==))
    # 000052  POP_JUMP_IF_FALSE 8 (to 72)
    # 000056  LOAD_FAST 2 (two)
    # 000058  PUSH_NULL
    # 000060  LOAD_FAST 3 (code)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 35 (to 6)
    # 000076  END_FOR
    # 000078  POP_TOP
    # 000080  RETURN_CONST 0 (None)
def dispatch_open(codes, one, two):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # match pattern leaves unconsumed pattern values
    ...
    # CPython 3.13, first line 16; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 36 (to 82)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 11 (to 48)
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (one)
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 3 (code)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  JUMP_BACKWARD 21 (to 6)
    # 000048  LOAD_CONST 2 (2)
    # 000050  COMPARE_OP 88 (bool(==))
    # 000054  POP_JUMP_IF_TRUE 2 (to 62)
    # 000058  JUMP_BACKWARD 28 (to 6)
    # 000062  LOAD_FAST 2 (two)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST 3 (code)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  JUMP_BACKWARD 38 (to 6)
    # 000082  END_FOR
    # 000084  POP_TOP
    # 000086  RETURN_CONST 0 (None)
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
    # CPython 3.13, first line 36; 116 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 50 (to 110)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 32 (to 90)
    # 000026  LOAD_FAST 3 (code)
    # 000028  COPY 1
    # 000030  LOAD_CONST 1 (1)
    # 000032  COMPARE_OP 88 (bool(==))
    # 000036  POP_JUMP_IF_FALSE 10 (to 60)
    # 000040  POP_TOP
    # 000042  LOAD_FAST 1 (one)
    # 000044  PUSH_NULL
    # 000046  LOAD_FAST 3 (code)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_FORWARD 13 (to 86)
    # 000060  LOAD_CONST 2 (2)
    # 000062  COMPARE_OP 88 (bool(==))
    # 000066  POP_JUMP_IF_FALSE 8 (to 86)
    # 000070  LOAD_FAST 2 (two)
    # 000072  PUSH_NULL
    # 000074  LOAD_FAST 3 (code)
    # 000076  CALL 1
    # 000084  POP_TOP
    # 000086  JUMP_BACKWARD 42 (to 6)
    # 000090  LOAD_FAST 2 (two)
    # 000092  PUSH_NULL
    # 000094  LOAD_FAST 3 (code)
    # 000096  CALL 1
    # 000104  POP_TOP
    # 000106  JUMP_BACKWARD 52 (to 6)
    # 000110  END_FOR
    # 000112  POP_TOP
    # 000114  RETURN_CONST 0 (None)
