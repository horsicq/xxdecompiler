# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(xs):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* split, collection, alias cleanup or reraising protocol is not proven
    ...
    # CPython 3.11, first line 3; 156 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (xs)
    # 000004  GET_ITER
    # 000006  FOR_ITER 72 (to 152)
    # 000008  STORE_FAST 1 (x)
    # 000010  NOP
    # 000012  LOAD_GLOBAL 1 (NULL + use)
    # 000024  LOAD_FAST 1 (x)
    # 000026  PRECALL 1
    # 000030  CALL 1
    # 000040  POP_TOP
    # 000042  JUMP_BACKWARD 19 (to 6)
    # 000044  PUSH_EXC_INFO
    # 000046  COPY 1
    # 000048  BUILD_LIST 0
    # 000050  SWAP 2
    # 000052  LOAD_GLOBAL 2 (ValueError)
    # 000064  CHECK_EG_MATCH
    # 000066  COPY 1
    # 000068  POP_JUMP_FORWARD_IF_NONE 27 (to 124)
    # 000070  STORE_FAST 2 (e)
    # 000072  LOAD_GLOBAL 5 (NULL + handle)
    # 000084  LOAD_FAST 2 (e)
    # 000086  PRECALL 1
    # 000090  CALL 1
    # 000100  POP_TOP
    # 000102  LOAD_CONST 0 (None)
    # 000104  STORE_FAST 2 (e)
    # 000106  DELETE_FAST 2 (e)
    # 000108  JUMP_FORWARD 6 (to 122)
    # 000110  LOAD_CONST 0 (None)
    # 000112  STORE_FAST 2 (e)
    # 000114  DELETE_FAST 2 (e)
    # 000116  LIST_APPEND 3
    # 000118  POP_TOP
    # 000120  JUMP_FORWARD 2 (to 126)
    # 000122  JUMP_FORWARD 1 (to 126)
    # 000124  POP_TOP
    # 000126  LIST_APPEND 1
    # 000128  PREP_RERAISE_STAR
    # 000130  COPY 1
    # 000132  POP_JUMP_FORWARD_IF_NOT_NONE 3 (to 140)
    # 000134  POP_TOP
    # 000136  POP_EXCEPT
    # 000138  JUMP_BACKWARD 67 (to 6)
    # 000140  SWAP 2
    # 000142  POP_EXCEPT
    # 000144  RERAISE 0
    # 000146  COPY 3
    # 000148  POP_EXCEPT
    # 000150  RERAISE 1
    # 000152  LOAD_FAST 0 (xs)
    # 000154  RETURN_VALUE
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: 86 0f 16 02 96 0e 41 09 05 a4 0f 37 0b b3 11 41
    # exception bytes +16: 09 05
