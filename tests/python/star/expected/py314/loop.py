# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(xs):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* split, collection, alias cleanup or reraising protocol is not proven
    ...
    # CPython 3.14, first line 3; 156 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST_BORROW 0 (xs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 15 (to 40)
    # 000010  STORE_FAST 1 (x)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (use + NULL)
    # 000024  LOAD_FAST_BORROW 1 (x)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 17 (to 6)
    # 000040  END_FOR
    # 000042  POP_ITER
    # 000044  LOAD_FAST_BORROW 0 (xs)
    # 000046  RETURN_VALUE
    # 000048  PUSH_EXC_INFO
    # 000050  BUILD_LIST 0
    # 000052  COPY 2
    # 000054  LOAD_GLOBAL 2 (ValueError)
    # 000064  CHECK_EG_MATCH
    # 000066  COPY 1
    # 000068  POP_JUMP_IF_NONE 25 (to 122)
    # 000072  NOT_TAKEN
    # 000074  STORE_FAST 2 (e)
    # 000076  LOAD_GLOBAL 5 (handle + NULL)
    # 000086  LOAD_FAST 2 (e)
    # 000088  CALL 1
    # 000096  POP_TOP
    # 000098  LOAD_CONST 0 (None)
    # 000100  STORE_FAST 2 (e)
    # 000102  DELETE_FAST 2 (e)
    # 000104  LIST_APPEND 1
    # 000106  JUMP_FORWARD 9 (to 126)
    # 000108  LOAD_CONST 0 (None)
    # 000110  STORE_FAST 2 (e)
    # 000112  DELETE_FAST 2 (e)
    # 000114  LIST_APPEND 3
    # 000116  POP_TOP
    # 000118  LIST_APPEND 1
    # 000120  JUMP_FORWARD 2 (to 126)
    # 000122  POP_TOP
    # 000124  LIST_APPEND 1
    # 000126  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000128  COPY 1
    # 000130  POP_JUMP_IF_NOT_NONE 5 (to 144)
    # 000134  NOT_TAKEN
    # 000136  POP_TOP
    # 000138  POP_EXCEPT
    # 000140  JUMP_BACKWARD 69 (to 6)
    # 000144  SWAP 2
    # 000146  POP_EXCEPT
    # 000148  RERAISE 0
    # 000150  COPY 3
    # 000152  POP_EXCEPT
    # 000154  RERAISE 1
    # exception table: 24 encoded bytes (validated)
    # exception bytes +0: 87 0b 18 02 98 0e 41 0b 05 a6 0b 36 0b b1 12 41
    # exception bytes +16: 0b 05 c1 04 01 41 0b 05
