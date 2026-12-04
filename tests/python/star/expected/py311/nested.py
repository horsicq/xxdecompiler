# INCOMPLETE Python module; marked fallback bodies are not recovered source
def f(x):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 3; 214 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  NOP
    # 000006  LOAD_GLOBAL 1 (NULL + use)
    # 000018  LOAD_FAST 0 (x)
    # 000020  PRECALL 1
    # 000024  CALL 1
    # 000034  POP_TOP
    # 000036  JUMP_FORWARD 54 (to 146)
    # 000038  PUSH_EXC_INFO
    # 000040  COPY 1
    # 000042  BUILD_LIST 0
    # 000044  SWAP 2
    # 000046  LOAD_GLOBAL 2 (ValueError)
    # 000058  CHECK_EG_MATCH
    # 000060  COPY 1
    # 000062  POP_JUMP_FORWARD_IF_NONE 27 (to 118)
    # 000064  STORE_FAST 1 (e)
    # 000066  LOAD_GLOBAL 5 (NULL + handle)
    # 000078  LOAD_FAST 1 (e)
    # 000080  PRECALL 1
    # 000084  CALL 1
    # 000094  POP_TOP
    # 000096  LOAD_CONST 0 (None)
    # 000098  STORE_FAST 1 (e)
    # 000100  DELETE_FAST 1 (e)
    # 000102  JUMP_FORWARD 6 (to 116)
    # 000104  LOAD_CONST 0 (None)
    # 000106  STORE_FAST 1 (e)
    # 000108  DELETE_FAST 1 (e)
    # 000110  LIST_APPEND 3
    # 000112  POP_TOP
    # 000114  JUMP_FORWARD 2 (to 120)
    # 000116  JUMP_FORWARD 1 (to 120)
    # 000118  POP_TOP
    # 000120  LIST_APPEND 1
    # 000122  PREP_RERAISE_STAR
    # 000124  COPY 1
    # 000126  POP_JUMP_FORWARD_IF_NOT_NONE 3 (to 134)
    # 000128  POP_TOP
    # 000130  POP_EXCEPT
    # 000132  JUMP_FORWARD 6 (to 146)
    # 000134  SWAP 2
    # 000136  POP_EXCEPT
    # 000138  RERAISE 0
    # 000140  COPY 3
    # 000142  POP_EXCEPT
    # 000144  RERAISE 1
    # 000146  JUMP_FORWARD 31 (to 210)
    # 000148  PUSH_EXC_INFO
    # 000150  LOAD_GLOBAL 6 (OSError)
    # 000162  CHECK_EXC_MATCH
    # 000164  POP_JUMP_FORWARD_IF_FALSE 18 (to 202)
    # 000166  POP_TOP
    # 000168  LOAD_GLOBAL 9 (NULL + other)
    # 000180  LOAD_FAST 0 (x)
    # 000182  PRECALL 1
    # 000186  CALL 1
    # 000196  POP_TOP
    # 000198  POP_EXCEPT
    # 000200  JUMP_FORWARD 4 (to 210)
    # 000202  RERAISE 0
    # 000204  COPY 3
    # 000206  POP_EXCEPT
    # 000208  RERAISE 1
    # 000210  LOAD_FAST 0 (x)
    # 000212  RETURN_VALUE
    # exception table: 41 encoded bytes (validated)
    # exception bytes +0: 83 0f 13 00 92 01 41 0a 00 93 0e 41 06 03 a1 0f
    # exception bytes +16: 34 09 b0 11 41 06 03 c1 01 08 41 0a 00 c1 0a 19
    # exception bytes +32: 41 26 03 c1 25 01 41 26 03
