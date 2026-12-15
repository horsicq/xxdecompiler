# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* split, collection, alias cleanup or reraising protocol is not proven
    ...
    # CPython 3.14, first line 3; 186 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_GLOBAL 1 (use + NULL)
    # 000014  LOAD_FAST_BORROW 0 (x)
    # 000016  CALL 1
    # 000024  POP_TOP
    # 000026  LOAD_FAST_BORROW 0 (x)
    # 000028  RETURN_VALUE
    # 000030  PUSH_EXC_INFO
    # 000032  BUILD_LIST 0
    # 000034  COPY 2
    # 000036  LOAD_GLOBAL 2 (ValueError)
    # 000046  CHECK_EG_MATCH
    # 000048  COPY 1
    # 000050  POP_JUMP_IF_NONE 49 (to 152)
    # 000054  NOT_TAKEN
    # 000056  STORE_FAST 1 (e)
    # 000058  LOAD_FAST 0 (x)
    # 000060  LOAD_SMALL_INT 1
    # 000062  COMPARE_OP 88 (bool(==))
    # 000066  POP_JUMP_IF_FALSE 17 (to 104)
    # 000070  NOT_TAKEN
    # 000072  LOAD_GLOBAL 5 (handle + NULL)
    # 000082  LOAD_FAST 1 (e)
    # 000084  CALL 1
    # 000092  POP_TOP
    # 000094  LOAD_CONST 1 (None)
    # 000096  STORE_FAST 1 (e)
    # 000098  DELETE_FAST 1 (e)
    # 000100  LIST_APPEND 1
    # 000102  JUMP_FORWARD 26 (to 156)
    # 000104  NOP
    # 000106  LOAD_GLOBAL 7 (other + NULL)
    # 000116  LOAD_FAST 1 (e)
    # 000118  CALL 1
    # 000126  POP_TOP
    # 000128  LOAD_CONST 1 (None)
    # 000130  STORE_FAST 1 (e)
    # 000132  DELETE_FAST 1 (e)
    # 000134  LIST_APPEND 1
    # 000136  JUMP_FORWARD 9 (to 156)
    # 000138  LOAD_CONST 1 (None)
    # 000140  STORE_FAST 1 (e)
    # 000142  DELETE_FAST 1 (e)
    # 000144  LIST_APPEND 3
    # 000146  POP_TOP
    # 000148  LIST_APPEND 1
    # 000150  JUMP_FORWARD 2 (to 156)
    # 000152  POP_TOP
    # 000154  LIST_APPEND 1
    # 000156  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000158  COPY 1
    # 000160  POP_JUMP_IF_NOT_NONE 5 (to 174)
    # 000164  NOT_TAKEN
    # 000166  POP_TOP
    # 000168  POP_EXCEPT
    # 000170  LOAD_FAST 0 (x)
    # 000172  RETURN_VALUE
    # 000174  SWAP 2
    # 000176  POP_EXCEPT
    # 000178  RERAISE 0
    # 000180  COPY 3
    # 000182  POP_EXCEPT
    # 000184  RERAISE 1
    # exception table: 36 encoded bytes (validated)
    # exception bytes +0: 82 0b 0f 00 8f 0e 41 1a 03 9d 12 41 05 09 af 05
    # exception bytes +16: 41 1a 03 b4 0c 41 05 09 c1 00 12 41 1a 03 c1 13
    # exception bytes +32: 01 41 1a 03
