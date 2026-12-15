# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.14, first line 3; 198 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (use + NULL)
    # 000016  LOAD_FAST_BORROW 0 (x)
    # 000018  CALL 1
    # 000026  POP_TOP
    # 000028  LOAD_FAST_BORROW 0 (x)
    # 000030  RETURN_VALUE
    # 000032  PUSH_EXC_INFO
    # 000034  BUILD_LIST 0
    # 000036  COPY 2
    # 000038  LOAD_GLOBAL 2 (ValueError)
    # 000048  CHECK_EG_MATCH
    # 000050  COPY 1
    # 000052  POP_JUMP_IF_NONE 25 (to 106)
    # 000056  NOT_TAKEN
    # 000058  STORE_FAST 1 (e)
    # 000060  LOAD_GLOBAL 5 (handle + NULL)
    # 000070  LOAD_FAST 1 (e)
    # 000072  CALL 1
    # 000080  POP_TOP
    # 000082  LOAD_CONST 0 (None)
    # 000084  STORE_FAST 1 (e)
    # 000086  DELETE_FAST 1 (e)
    # 000088  LIST_APPEND 1
    # 000090  JUMP_FORWARD 9 (to 110)
    # 000092  LOAD_CONST 0 (None)
    # 000094  STORE_FAST 1 (e)
    # 000096  DELETE_FAST 1 (e)
    # 000098  LIST_APPEND 3
    # 000100  POP_TOP
    # 000102  LIST_APPEND 1
    # 000104  JUMP_FORWARD 2 (to 110)
    # 000106  POP_TOP
    # 000108  LIST_APPEND 1
    # 000110  CALL_INTRINSIC_2 1 (INTRINSIC_PREP_RERAISE_STAR)
    # 000112  COPY 1
    # 000114  POP_JUMP_IF_NOT_NONE 5 (to 128)
    # 000118  NOT_TAKEN
    # 000120  POP_TOP
    # 000122  POP_EXCEPT
    # 000124  LOAD_FAST 0 (x)
    # 000126  RETURN_VALUE
    # 000128  SWAP 2
    # 000130  POP_EXCEPT
    # 000132  RERAISE 0
    # 000134  COPY 3
    # 000136  POP_EXCEPT
    # 000138  RERAISE 1
    # 000140  PUSH_EXC_INFO
    # 000142  LOAD_GLOBAL 6 (OSError)
    # 000152  CHECK_EXC_MATCH
    # 000154  POP_JUMP_IF_FALSE 16 (to 190)
    # 000158  NOT_TAKEN
    # 000160  POP_TOP
    # 000162  LOAD_GLOBAL 9 (other + NULL)
    # 000172  LOAD_FAST 0 (x)
    # 000174  CALL 1
    # 000182  POP_TOP
    # 000184  POP_EXCEPT
    # 000186  LOAD_FAST 0 (x)
    # 000188  RETURN_VALUE
    # 000190  RERAISE 0
    # 000192  COPY 3
    # 000194  POP_EXCEPT
    # 000196  RERAISE 1
    # exception table: 46 encoded bytes (validated)
    # exception bytes +0: 83 0b 10 00 90 0e 41 03 03 9e 0b 2e 09 a9 12 41
    # exception bytes +16: 03 03 bc 01 41 03 03 bd 01 41 06 00 c1 00 06 41
    # exception bytes +32: 06 00 c1 06 16 41 20 03 c1 1f 01 41 20 03
