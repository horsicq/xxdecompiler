# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* source suites or continuation copies are not proven
    ...
    if False:
        yield None
    # CPython 3.13, first line 3; 132 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  NOP
    # 000008  LOAD_FAST 0 (x)
    # 000010  YIELD_VALUE 0
    # 000012  RESUME 1
    # 000014  POP_TOP
    # 000016  LOAD_FAST 0 (x)
    # 000018  YIELD_VALUE 0
    # 000020  RESUME 5
    # 000022  POP_TOP
    # 000024  RETURN_CONST 0 (None)
    # 000026  PUSH_EXC_INFO
    # 000028  BUILD_LIST 0
    # 000030  COPY 2
    # 000032  LOAD_GLOBAL 0 (ValueError)
    # 000042  CHECK_EG_MATCH
    # 000044  COPY 1
    # 000046  POP_JUMP_IF_NONE 24 (to 98)
    # 000050  STORE_FAST 1 (e)
    # 000052  LOAD_GLOBAL 3 (handle + NULL)
    # 000062  LOAD_FAST 1 (e)
    # 000064  CALL 1
    # 000072  POP_TOP
    # 000074  LOAD_CONST 0 (None)
    # 000076  STORE_FAST 1 (e)
    # 000078  DELETE_FAST 1 (e)
    # 000080  LIST_APPEND 1
    # 000082  JUMP_FORWARD 9 (to 102)
    # 000084  LOAD_CONST 0 (None)
    # 000086  STORE_FAST 1 (e)
    # 000088  DELETE_FAST 1 (e)
    # 000090  LIST_APPEND 3
    # 000092  POP_TOP
    # 000094  LIST_APPEND 1
    # 000096  JUMP_FORWARD 2 (to 102)
    # 000098  POP_TOP
    # 000100  LIST_APPEND 1
    # 000102  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000104  COPY 1
    # 000106  POP_JUMP_IF_NOT_NONE 3 (to 116)
    # 000110  POP_TOP
    # 000112  POP_EXCEPT
    # 000114  JUMP_BACKWARD_NO_INTERRUPT 50 (to 16)
    # 000116  SWAP 2
    # 000118  POP_EXCEPT
    # 000120  RERAISE 0
    # 000122  COPY 3
    # 000124  POP_EXCEPT
    # 000126  RERAISE 1
    # 000128  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000130  RERAISE 1
    # exception table: 31 encoded bytes (validated)
    # exception bytes +0: 82 01 41 00 01 84 04 0d 00 88 05 41 00 01 8d 0d
    # exception bytes +16: 3d 03 9a 0b 2a 09 a5 13 3d 03 b8 08 41 00 01
