# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* source suites or continuation copies are not proven
    ...
    if False:
        yield None
    # CPython 3.12, first line 3; 126 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  NOP
    # 000008  LOAD_FAST 0 (x)
    # 000010  YIELD_VALUE 2
    # 000012  RESUME 1
    # 000014  POP_TOP
    # 000016  LOAD_FAST 0 (x)
    # 000018  YIELD_VALUE 1
    # 000020  RESUME 1
    # 000022  POP_TOP
    # 000024  RETURN_CONST 0 (None)
    # 000026  PUSH_EXC_INFO
    # 000028  BUILD_LIST 0
    # 000030  COPY 2
    # 000032  LOAD_GLOBAL 0 (ValueError)
    # 000042  CHECK_EG_MATCH
    # 000044  COPY 1
    # 000046  POP_JUMP_IF_NONE 23 (to 94)
    # 000048  STORE_FAST 1 (e)
    # 000050  LOAD_GLOBAL 3 (NULL + handle)
    # 000060  LOAD_FAST 1 (e)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  LOAD_CONST 0 (None)
    # 000074  STORE_FAST 1 (e)
    # 000076  DELETE_FAST 1 (e)
    # 000078  JUMP_FORWARD 6 (to 92)
    # 000080  LOAD_CONST 0 (None)
    # 000082  STORE_FAST 1 (e)
    # 000084  DELETE_FAST 1 (e)
    # 000086  LIST_APPEND 3
    # 000088  POP_TOP
    # 000090  JUMP_FORWARD 2 (to 96)
    # 000092  JUMP_FORWARD 1 (to 96)
    # 000094  POP_TOP
    # 000096  LIST_APPEND 1
    # 000098  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000100  COPY 1
    # 000102  POP_JUMP_IF_NOT_NONE 3 (to 110)
    # 000104  POP_TOP
    # 000106  POP_EXCEPT
    # 000108  JUMP_BACKWARD 47 (to 16)
    # 000110  SWAP 2
    # 000112  POP_EXCEPT
    # 000114  RERAISE 0
    # 000116  COPY 3
    # 000118  POP_EXCEPT
    # 000120  RERAISE 1
    # 000122  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000124  RERAISE 1
    # exception table: 28 encoded bytes (validated)
    # exception bytes +0: 82 01 3d 01 84 04 0d 00 88 05 3d 01 8d 0c 3a 03
    # exception bytes +16: 99 0b 28 09 a4 11 3a 03 b5 08 3d 01
