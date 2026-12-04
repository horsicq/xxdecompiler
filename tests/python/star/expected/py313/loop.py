# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(xs):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* split, collection, alias cleanup or reraising protocol is not proven
    ...
    # CPython 3.13, first line 3; 152 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (xs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 15 (to 40)
    # 000010  STORE_FAST 1 (x)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (use + NULL)
    # 000024  LOAD_FAST 1 (x)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 17 (to 6)
    # 000040  END_FOR
    # 000042  POP_TOP
    # 000044  LOAD_FAST 0 (xs)
    # 000046  RETURN_VALUE
    # 000048  PUSH_EXC_INFO
    # 000050  BUILD_LIST 0
    # 000052  COPY 2
    # 000054  LOAD_GLOBAL 2 (ValueError)
    # 000064  CHECK_EG_MATCH
    # 000066  COPY 1
    # 000068  POP_JUMP_IF_NONE 24 (to 120)
    # 000072  STORE_FAST 2 (e)
    # 000074  LOAD_GLOBAL 5 (handle + NULL)
    # 000084  LOAD_FAST 2 (e)
    # 000086  CALL 1
    # 000094  POP_TOP
    # 000096  LOAD_CONST 0 (None)
    # 000098  STORE_FAST 2 (e)
    # 000100  DELETE_FAST 2 (e)
    # 000102  LIST_APPEND 1
    # 000104  JUMP_FORWARD 9 (to 124)
    # 000106  LOAD_CONST 0 (None)
    # 000108  STORE_FAST 2 (e)
    # 000110  DELETE_FAST 2 (e)
    # 000112  LIST_APPEND 3
    # 000114  POP_TOP
    # 000116  LIST_APPEND 1
    # 000118  JUMP_FORWARD 2 (to 124)
    # 000120  POP_TOP
    # 000122  LIST_APPEND 1
    # 000124  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000126  COPY 1
    # 000128  POP_JUMP_IF_NOT_NONE 4 (to 140)
    # 000132  POP_TOP
    # 000134  POP_EXCEPT
    # 000136  JUMP_BACKWARD 67 (to 6)
    # 000140  SWAP 2
    # 000142  POP_EXCEPT
    # 000144  RERAISE 0
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: 87 0b 18 02 98 0d 41 09 05 a5 0b 35 0b b0 13 41
    # exception bytes +16: 09 05
