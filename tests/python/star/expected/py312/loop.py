# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(xs):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* split, collection, alias cleanup or reraising protocol is not proven
    ...
    # CPython 3.12, first line 3; 140 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (xs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 14 (to 38)
    # 000010  STORE_FAST 1 (x)
    # 000012  NOP
    # 000014  LOAD_GLOBAL 1 (NULL + use)
    # 000024  LOAD_FAST 1 (x)
    # 000026  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_BACKWARD 16 (to 6)
    # 000038  END_FOR
    # 000040  LOAD_FAST 0 (xs)
    # 000042  RETURN_VALUE
    # 000044  PUSH_EXC_INFO
    # 000046  BUILD_LIST 0
    # 000048  COPY 2
    # 000050  LOAD_GLOBAL 2 (ValueError)
    # 000060  CHECK_EG_MATCH
    # 000062  COPY 1
    # 000064  POP_JUMP_IF_NONE 23 (to 112)
    # 000066  STORE_FAST 2 (e)
    # 000068  LOAD_GLOBAL 5 (NULL + handle)
    # 000078  LOAD_FAST 2 (e)
    # 000080  CALL 1
    # 000088  POP_TOP
    # 000090  LOAD_CONST 0 (None)
    # 000092  STORE_FAST 2 (e)
    # 000094  DELETE_FAST 2 (e)
    # 000096  JUMP_FORWARD 6 (to 110)
    # 000098  LOAD_CONST 0 (None)
    # 000100  STORE_FAST 2 (e)
    # 000102  DELETE_FAST 2 (e)
    # 000104  LIST_APPEND 3
    # 000106  POP_TOP
    # 000108  JUMP_FORWARD 2 (to 114)
    # 000110  JUMP_FORWARD 1 (to 114)
    # 000112  POP_TOP
    # 000114  LIST_APPEND 1
    # 000116  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000118  COPY 1
    # 000120  POP_JUMP_IF_NOT_NONE 3 (to 128)
    # 000122  POP_TOP
    # 000124  POP_EXCEPT
    # 000126  JUMP_BACKWARD 61 (to 6)
    # 000128  SWAP 2
    # 000130  POP_EXCEPT
    # 000132  RERAISE 0
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: 87 0b 16 02 96 0c 41 03 05 a2 0b 31 0b ad 11 41
    # exception bytes +16: 03 05
