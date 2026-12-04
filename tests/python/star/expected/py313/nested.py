# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.13, first line 3; 192 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (use + NULL)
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
    # 000052  POP_JUMP_IF_NONE 24 (to 104)
    # 000056  STORE_FAST 1 (e)
    # 000058  LOAD_GLOBAL 5 (handle + NULL)
    # 000068  LOAD_FAST 1 (e)
    # 000070  CALL 1
    # 000078  POP_TOP
    # 000080  LOAD_CONST 0 (None)
    # 000082  STORE_FAST 1 (e)
    # 000084  DELETE_FAST 1 (e)
    # 000086  LIST_APPEND 1
    # 000088  JUMP_FORWARD 9 (to 108)
    # 000090  LOAD_CONST 0 (None)
    # 000092  STORE_FAST 1 (e)
    # 000094  DELETE_FAST 1 (e)
    # 000096  LIST_APPEND 3
    # 000098  POP_TOP
    # 000100  LIST_APPEND 1
    # 000102  JUMP_FORWARD 2 (to 108)
    # 000104  POP_TOP
    # 000106  LIST_APPEND 1
    # 000108  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000110  COPY 1
    # 000112  POP_JUMP_IF_NOT_NONE 4 (to 124)
    # 000116  POP_TOP
    # 000118  POP_EXCEPT
    # 000120  LOAD_FAST 0 (x)
    # 000122  RETURN_VALUE
    # 000124  SWAP 2
    # 000126  POP_EXCEPT
    # 000128  RERAISE 0
    # 000130  COPY 3
    # 000132  POP_EXCEPT
    # 000134  RERAISE 1
    # 000136  PUSH_EXC_INFO
    # 000138  LOAD_GLOBAL 6 (OSError)
    # 000148  CHECK_EXC_MATCH
    # 000150  POP_JUMP_IF_FALSE 15 (to 184)
    # 000154  POP_TOP
    # 000156  LOAD_GLOBAL 9 (other + NULL)
    # 000166  LOAD_FAST 0 (x)
    # 000168  CALL 1
    # 000176  POP_TOP
    # 000178  POP_EXCEPT
    # 000180  LOAD_FAST 0 (x)
    # 000182  RETURN_VALUE
    # 000184  RERAISE 0
    # 000186  COPY 3
    # 000188  POP_EXCEPT
    # 000190  RERAISE 1
    # exception table: 40 encoded bytes (validated)
    # exception bytes +0: 83 0b 10 00 90 0d 41 01 03 9d 0b 2d 09 a8 13 41
    # exception bytes +16: 01 03 bb 01 41 04 00 be 06 41 04 00 c1 04 15 41
    # exception bytes +32: 1d 03 c1 1c 01 41 1d 03
