# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.12, first line 3; 184 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (NULL + use)
    # 000016  LOAD_FAST 0 (x)
    # 000018  CALL 1
    # 000026  POP_TOP
    # 000028  LOAD_FAST 0 (x)
    # 000030  RETURN_VALUE
    # 000032  PUSH_EXC_INFO
    # 000034  BUILD_LIST 0
    # 000036  COPY 2
    # 000038  LOAD_GLOBAL 2 (ValueError)
    # 000048  CHECK_EG_MATCH
    # 000050  COPY 1
    # 000052  POP_JUMP_IF_NONE 23 (to 100)
    # 000054  STORE_FAST 1 (e)
    # 000056  LOAD_GLOBAL 5 (NULL + handle)
    # 000066  LOAD_FAST 1 (e)
    # 000068  CALL 1
    # 000076  POP_TOP
    # 000078  LOAD_CONST 0 (None)
    # 000080  STORE_FAST 1 (e)
    # 000082  DELETE_FAST 1 (e)
    # 000084  JUMP_FORWARD 6 (to 98)
    # 000086  LOAD_CONST 0 (None)
    # 000088  STORE_FAST 1 (e)
    # 000090  DELETE_FAST 1 (e)
    # 000092  LIST_APPEND 3
    # 000094  POP_TOP
    # 000096  JUMP_FORWARD 2 (to 102)
    # 000098  JUMP_FORWARD 1 (to 102)
    # 000100  POP_TOP
    # 000102  LIST_APPEND 1
    # 000104  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000106  COPY 1
    # 000108  POP_JUMP_IF_NOT_NONE 4 (to 118)
    # 000110  POP_TOP
    # 000112  POP_EXCEPT
    # 000114  LOAD_FAST 0 (x)
    # 000116  RETURN_VALUE
    # 000118  SWAP 2
    # 000120  POP_EXCEPT
    # 000122  RERAISE 0
    # 000124  COPY 3
    # 000126  POP_EXCEPT
    # 000128  RERAISE 1
    # 000130  PUSH_EXC_INFO
    # 000132  LOAD_GLOBAL 6 (OSError)
    # 000142  CHECK_EXC_MATCH
    # 000144  POP_JUMP_IF_FALSE 15 (to 176)
    # 000146  POP_TOP
    # 000148  LOAD_GLOBAL 9 (NULL + other)
    # 000158  LOAD_FAST 0 (x)
    # 000160  CALL 1
    # 000168  POP_TOP
    # 000170  POP_EXCEPT
    # 000172  LOAD_FAST 0 (x)
    # 000174  RETURN_VALUE
    # 000176  RERAISE 0
    # 000178  COPY 3
    # 000180  POP_EXCEPT
    # 000182  RERAISE 1
    # exception table: 38 encoded bytes (validated)
    # exception bytes +0: 83 0b 10 00 90 0c 3e 03 9c 0b 2b 09 a7 11 3e 03
    # exception bytes +16: b8 01 41 01 00 bb 06 41 01 00 c1 01 14 41 19 03
    # exception bytes +32: c1 18 01 41 19 03
