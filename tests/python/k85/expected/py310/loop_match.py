# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dispatch(codes, one, two):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # match pattern stack operation is not modelled faithfully
    ...
    # CPython 3.10, first line 6; 50 code bytes
    # 000000  LOAD_FAST 0 (codes)
    # 000002  GET_ITER
    # 000004  FOR_ITER 20 (to 46)
    # 000006  STORE_FAST 3 (code)
    # 000008  LOAD_FAST 3 (code)
    # 000010  DUP_TOP
    # 000012  LOAD_CONST 1 (1)
    # 000014  COMPARE_OP 2 (==)
    # 000016  POP_JUMP_IF_FALSE 15 (to 30)
    # 000018  POP_TOP
    # 000020  LOAD_FAST 1 (one)
    # 000022  LOAD_FAST 3 (code)
    # 000024  CALL_FUNCTION 1
    # 000026  POP_TOP
    # 000028  JUMP_FORWARD 7 (to 44)
    # 000030  LOAD_CONST 2 (2)
    # 000032  COMPARE_OP 2 (==)
    # 000034  POP_JUMP_IF_FALSE 22 (to 44)
    # 000036  LOAD_FAST 2 (two)
    # 000038  LOAD_FAST 3 (code)
    # 000040  CALL_FUNCTION 1
    # 000042  POP_TOP
    # 000044  JUMP_ABSOLUTE 2 (to 4)
    # 000046  LOAD_CONST 0 (None)
    # 000048  RETURN_VALUE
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
    # CPython 3.10, first line 36; 64 code bytes
    # 000000  LOAD_FAST 0 (codes)
    # 000002  GET_ITER
    # 000004  FOR_ITER 27 (to 60)
    # 000006  STORE_FAST 3 (code)
    # 000008  LOAD_FAST 3 (code)
    # 000010  POP_JUMP_IF_FALSE 25 (to 50)
    # 000012  LOAD_FAST 3 (code)
    # 000014  DUP_TOP
    # 000016  LOAD_CONST 1 (1)
    # 000018  COMPARE_OP 2 (==)
    # 000020  POP_JUMP_IF_FALSE 17 (to 34)
    # 000022  POP_TOP
    # 000024  LOAD_FAST 1 (one)
    # 000026  LOAD_FAST 3 (code)
    # 000028  CALL_FUNCTION 1
    # 000030  POP_TOP
    # 000032  JUMP_FORWARD 7 (to 48)
    # 000034  LOAD_CONST 2 (2)
    # 000036  COMPARE_OP 2 (==)
    # 000038  POP_JUMP_IF_FALSE 24 (to 48)
    # 000040  LOAD_FAST 2 (two)
    # 000042  LOAD_FAST 3 (code)
    # 000044  CALL_FUNCTION 1
    # 000046  POP_TOP
    # 000048  JUMP_ABSOLUTE 2 (to 4)
    # 000050  LOAD_FAST 2 (two)
    # 000052  LOAD_FAST 3 (code)
    # 000054  CALL_FUNCTION 1
    # 000056  POP_TOP
    # 000058  JUMP_ABSOLUTE 2 (to 4)
    # 000060  LOAD_CONST 0 (None)
    # 000062  RETURN_VALUE
