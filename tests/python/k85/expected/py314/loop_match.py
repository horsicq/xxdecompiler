# INCOMPLETE Python module; marked fallback bodies are not recovered source
def dispatch(codes, one, two):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 6; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 35 (to 80)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_SMALL_INT 1
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 11 (to 48)
    # 000026  NOT_TAKEN
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 1 (one)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (code)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 14 (to 76)
    # 000048  LOAD_SMALL_INT 2
    # 000050  COMPARE_OP 88 (bool(==))
    # 000054  POP_JUMP_IF_FALSE 9 (to 76)
    # 000058  NOT_TAKEN
    # 000060  LOAD_FAST_BORROW 2 (two)
    # 000062  PUSH_NULL
    # 000064  LOAD_FAST_BORROW 3 (code)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  JUMP_BACKWARD 37 (to 6)
    # 000080  END_FOR
    # 000082  POP_ITER
    # 000084  LOAD_CONST 1 (None)
    # 000086  RETURN_VALUE
def dispatch_open(codes, one, two):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 16; 94 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 38 (to 86)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_SMALL_INT 1
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 12 (to 50)
    # 000026  NOT_TAKEN
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 1 (one)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (code)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 22 (to 6)
    # 000050  LOAD_SMALL_INT 2
    # 000052  COMPARE_OP 88 (bool(==))
    # 000056  POP_JUMP_IF_TRUE 3 (to 66)
    # 000060  NOT_TAKEN
    # 000062  JUMP_BACKWARD 30 (to 6)
    # 000066  LOAD_FAST_BORROW 2 (two)
    # 000068  PUSH_NULL
    # 000070  LOAD_FAST_BORROW 3 (code)
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  JUMP_BACKWARD 40 (to 6)
    # 000086  END_FOR
    # 000088  POP_ITER
    # 000090  LOAD_CONST 1 (None)
    # 000092  RETURN_VALUE
def dispatch_skip(codes, one, two):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 25; 106 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 44 (to 98)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST 3 (code)
    # 000014  COPY 1
    # 000016  LOAD_SMALL_INT 1
    # 000018  COMPARE_OP 88 (bool(==))
    # 000022  POP_JUMP_IF_FALSE 12 (to 50)
    # 000026  NOT_TAKEN
    # 000028  POP_TOP
    # 000030  LOAD_FAST_BORROW 1 (one)
    # 000032  PUSH_NULL
    # 000034  LOAD_FAST_BORROW 3 (code)
    # 000036  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_BACKWARD 22 (to 6)
    # 000050  LOAD_SMALL_INT 2
    # 000052  COMPARE_OP 88 (bool(==))
    # 000056  POP_JUMP_IF_FALSE 9 (to 78)
    # 000060  NOT_TAKEN
    # 000062  LOAD_FAST_BORROW 2 (two)
    # 000064  PUSH_NULL
    # 000066  LOAD_FAST_BORROW 3 (code)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  LOAD_FAST_BORROW 1 (one)
    # 000080  PUSH_NULL
    # 000082  LOAD_CONST 1 (None)
    # 000084  CALL 1
    # 000092  POP_TOP
    # 000094  JUMP_BACKWARD 46 (to 6)
    # 000098  END_FOR
    # 000100  POP_ITER
    # 000102  LOAD_CONST 1 (None)
    # 000104  RETURN_VALUE
def dispatch_guard(codes, one, two):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.14, first line 36; 124 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (codes)
    # 000004  GET_ITER
    # 000006  FOR_ITER 53 (to 116)
    # 000010  STORE_FAST 3 (code)
    # 000012  LOAD_FAST_BORROW 3 (code)
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 35 (to 96)
    # 000026  NOT_TAKEN
    # 000028  LOAD_FAST 3 (code)
    # 000030  COPY 1
    # 000032  LOAD_SMALL_INT 1
    # 000034  COMPARE_OP 88 (bool(==))
    # 000038  POP_JUMP_IF_FALSE 11 (to 64)
    # 000042  NOT_TAKEN
    # 000044  POP_TOP
    # 000046  LOAD_FAST_BORROW 1 (one)
    # 000048  PUSH_NULL
    # 000050  LOAD_FAST_BORROW 3 (code)
    # 000052  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_FORWARD 14 (to 92)
    # 000064  LOAD_SMALL_INT 2
    # 000066  COMPARE_OP 88 (bool(==))
    # 000070  POP_JUMP_IF_FALSE 9 (to 92)
    # 000074  NOT_TAKEN
    # 000076  LOAD_FAST_BORROW 2 (two)
    # 000078  PUSH_NULL
    # 000080  LOAD_FAST_BORROW 3 (code)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  JUMP_BACKWARD 45 (to 6)
    # 000096  LOAD_FAST_BORROW 2 (two)
    # 000098  PUSH_NULL
    # 000100  LOAD_FAST_BORROW 3 (code)
    # 000102  CALL 1
    # 000110  POP_TOP
    # 000112  JUMP_BACKWARD 55 (to 6)
    # 000116  END_FOR
    # 000118  POP_ITER
    # 000120  LOAD_CONST 1 (None)
    # 000122  RETURN_VALUE
