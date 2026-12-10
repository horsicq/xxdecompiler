# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dispatch(codes, one, two):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.12, first line 6; 74 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 30 (to 70)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 40 (==)
    # 000022  POP_JUMP_IF_FALSE 10 (to 44)
    # 000024  POP_TOP
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 1 (one)
    # 000030  LOAD_FAST 3 (code)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_FORWARD 12 (to 68)
    # 000044  LOAD_CONST 2 (2)
    # 000046  COMPARE_OP 40 (==)
    # 000050  POP_JUMP_IF_FALSE 8 (to 68)
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 2 (two)
    # 000056  LOAD_FAST 3 (code)
    # 000058  CALL 1
    # 000066  POP_TOP
    # 000068  JUMP_BACKWARD 32 (to 6)
    # 000070  END_FOR
    # 000072  RETURN_CONST 0 (None)
def dispatch_open(codes, one, two):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # match pattern leaves unconsumed pattern values
    ...
    # CPython 3.12, first line 16; 76 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 31 (to 72)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 40 (==)
    # 000022  POP_JUMP_IF_FALSE 10 (to 44)
    # 000024  POP_TOP
    # 000026  PUSH_NULL
    # 000028  LOAD_FAST 1 (one)
    # 000030  LOAD_FAST 3 (code)
    # 000032  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 19 (to 6)
    # 000044  LOAD_CONST 2 (2)
    # 000046  COMPARE_OP 40 (==)
    # 000050  POP_JUMP_IF_TRUE 1 (to 54)
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  PUSH_NULL
    # 000056  LOAD_FAST 2 (two)
    # 000058  LOAD_FAST 3 (code)
    # 000060  CALL 1
    # 000068  POP_TOP
    # 000070  JUMP_BACKWARD 33 (to 6)
    # 000072  END_FOR
    # 000074  RETURN_CONST 0 (None)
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
    # CPython 3.12, first line 36; 96 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 41 (to 92)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  POP_JUMP_IF_FALSE 29 (to 74)
    # 000016  LOAD_FAST 3 (code)
    # 000018  COPY 1
    # 000020  LOAD_CONST 1 (1)
    # 000022  COMPARE_OP 40 (==)
    # 000026  POP_JUMP_IF_FALSE 10 (to 48)
    # 000028  POP_TOP
    # 000030  PUSH_NULL
    # 000032  LOAD_FAST 1 (one)
    # 000034  LOAD_FAST 3 (code)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 12 (to 72)
    # 000048  LOAD_CONST 2 (2)
    # 000050  COMPARE_OP 40 (==)
    # 000054  POP_JUMP_IF_FALSE 8 (to 72)
    # 000056  PUSH_NULL
    # 000058  LOAD_FAST 2 (two)
    # 000060  LOAD_FAST 3 (code)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 34 (to 6)
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST 2 (two)
    # 000078  LOAD_FAST 3 (code)
    # 000080  CALL 1
    # 000088  POP_TOP
    # 000090  JUMP_BACKWARD 43 (to 6)
    # 000092  END_FOR
    # 000094  RETURN_CONST 0 (None)
