# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* split, collection, alias cleanup or reraising protocol is not proven
    ...
    # CPython 3.13, first line 3; 180 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (use + NULL)
    # 000014  LOAD_FAST 0 (x)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (x)
    # 000028  RETURN_VALUE
    # 000030  PUSH_EXC_INFO
    # 000032  BUILD_LIST 0
    # 000034  COPY 2
    # 000036  LOAD_GLOBAL 2 (ValueError)
    # 000046  CHECK_EG_MATCH
    # 000048  COPY 1
    # 000050  POP_JUMP_IF_NONE 47 (to 148)
    # 000054  STORE_FAST 1 (e)
    # 000056  LOAD_FAST 0 (x)
    # 000058  LOAD_CONST 1 (1)
    # 000060  COMPARE_OP 88 (bool(==))
    # 000064  POP_JUMP_IF_FALSE 16 (to 100)
    # 000068  LOAD_GLOBAL 5 (handle + NULL)
    # 000078  LOAD_FAST 1 (e)
    # 000080  CALL 1
    # 000088  POP_TOP
    # 000090  LOAD_CONST 0 (None)
    # 000092  STORE_FAST 1 (e)
    # 000094  DELETE_FAST 1 (e)
    # 000096  LIST_APPEND 1
    # 000098  JUMP_FORWARD 26 (to 152)
    # 000100  NOP
    # 000102  LOAD_GLOBAL 7 (other + NULL)
    # 000112  LOAD_FAST 1 (e)
    # 000114  CALL 1
    # 000122  POP_TOP
    # 000124  LOAD_CONST 0 (None)
    # 000126  STORE_FAST 1 (e)
    # 000128  DELETE_FAST 1 (e)
    # 000130  LIST_APPEND 1
    # 000132  JUMP_FORWARD 9 (to 152)
    # 000134  LOAD_CONST 0 (None)
    # 000136  STORE_FAST 1 (e)
    # 000138  DELETE_FAST 1 (e)
    # 000140  LIST_APPEND 3
    # 000142  POP_TOP
    # 000144  LIST_APPEND 1
    # 000146  JUMP_FORWARD 2 (to 152)
    # 000148  POP_TOP
    # 000150  LIST_APPEND 1
    # 000152  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000154  COPY 1
    # 000156  POP_JUMP_IF_NOT_NONE 4 (to 168)
    # 000160  POP_TOP
    # 000162  POP_EXCEPT
    # 000164  LOAD_FAST 0 (x)
    # 000166  RETURN_VALUE
    # 000168  SWAP 2
    # 000170  POP_EXCEPT
    # 000172  RERAISE 0
    # 000174  COPY 3
    # 000176  POP_EXCEPT
    # 000178  RERAISE 1
    # exception table: 29 encoded bytes (validated)
    # exception bytes +0: 82 0b 0f 00 8f 0d 41 17 03 9c 11 41 03 09 ad 05
    # exception bytes +16: 41 17 03 b2 0c 41 03 09 be 13 41 17 03
