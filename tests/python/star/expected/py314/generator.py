# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # except* source suites or continuation copies are not proven
    ...
    if False:
        yield None
    # CPython 3.14, first line 3; 138 code bytes
    # 000000  RETURN_GENERATOR
    # 000002  POP_TOP
    # 000004  RESUME 0
    # 000006  NOP
    # 000008  LOAD_FAST_BORROW 0 (x)
    # 000010  YIELD_VALUE 0
    # 000012  RESUME 1
    # 000014  POP_TOP
    # 000016  LOAD_FAST 0 (x)
    # 000018  YIELD_VALUE 0
    # 000020  RESUME 5
    # 000022  POP_TOP
    # 000024  LOAD_CONST 0 (None)
    # 000026  RETURN_VALUE
    # 000028  PUSH_EXC_INFO
    # 000030  BUILD_LIST 0
    # 000032  COPY 2
    # 000034  LOAD_GLOBAL 0 (ValueError)
    # 000044  CHECK_EG_MATCH
    # 000046  COPY 1
    # 000048  POP_JUMP_IF_NONE 25 (to 102)
    # 000052  NOT_TAKEN
    # 000054  STORE_FAST 1 (e)
    # 000056  LOAD_GLOBAL 3 (handle + NULL)
    # 000066  LOAD_FAST 1 (e)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  LOAD_CONST 0 (None)
    # 000080  STORE_FAST 1 (e)
    # 000082  DELETE_FAST 1 (e)
    # 000084  LIST_APPEND 1
    # 000086  JUMP_FORWARD 9 (to 106)
    # 000088  LOAD_CONST 0 (None)
    # 000090  STORE_FAST 1 (e)
    # 000092  DELETE_FAST 1 (e)
    # 000094  LIST_APPEND 3
    # 000096  POP_TOP
    # 000098  LIST_APPEND 1
    # 000100  JUMP_FORWARD 2 (to 106)
    # 000102  POP_TOP
    # 000104  LIST_APPEND 1
    # 000106  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000108  COPY 1
    # 000110  POP_JUMP_IF_NOT_NONE 4 (to 122)
    # 000114  NOT_TAKEN
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  JUMP_BACKWARD_NO_INTERRUPT 53 (to 16)
    # 000122  SWAP 2
    # 000124  POP_EXCEPT
    # 000126  RERAISE 0
    # 000128  COPY 3
    # 000130  POP_EXCEPT
    # 000132  RERAISE 1
    # 000134  CALL_INTRINSIC_1 3 (INTRINSIC_STOPITERATION_ERROR)
    # 000136  RERAISE 1
    # exception table: 38 encoded bytes (validated)
    # exception bytes +0: 82 01 41 03 01 84 04 0e 00 88 06 41 03 01 8e 0e
    # exception bytes +16: 41 00 03 9c 0b 2c 09 a7 12 41 00 03 ba 01 41 00
    # exception bytes +32: 03 bb 08 41 03 01
