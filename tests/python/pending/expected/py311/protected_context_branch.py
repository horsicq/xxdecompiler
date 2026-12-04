# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, values, enabled):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # adjacent context-manager return copies require additional exit provenance
    ...
    # CPython 3.11, first line 5; 254 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (enabled)
    # 000004  POP_JUMP_FORWARD_IF_FALSE 122 (to 250)
    # 000006  NOP
    # 000008  LOAD_FAST 0 (manager)
    # 000010  POP_JUMP_FORWARD_IF_NONE 65 (to 142)
    # 000012  LOAD_FAST 0 (manager)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 1 (values)
    # 000020  GET_ITER
    # 000022  FOR_ITER 17 (to 58)
    # 000024  STORE_FAST 3 (value)
    # 000026  LOAD_GLOBAL 1 (NULL + use)
    # 000038  LOAD_FAST 3 (value)
    # 000040  PRECALL 1
    # 000044  CALL 1
    # 000054  POP_TOP
    # 000056  JUMP_BACKWARD 18 (to 22)
    # 000058  LOAD_GLOBAL 3 (NULL + finish)
    # 000070  LOAD_FAST 1 (values)
    # 000072  PRECALL 1
    # 000076  CALL 1
    # 000086  POP_TOP
    # 000088  LOAD_CONST 0 (None)
    # 000090  LOAD_CONST 0 (None)
    # 000092  LOAD_CONST 0 (None)
    # 000094  PRECALL 2
    # 000098  CALL 2
    # 000108  POP_TOP
    # 000110  JUMP_FORWARD 13 (to 138)
    # 000112  PUSH_EXC_INFO
    # 000114  WITH_EXCEPT_START
    # 000116  POP_JUMP_FORWARD_IF_TRUE 4 (to 126)
    # 000118  RERAISE 2
    # 000120  COPY 3
    # 000122  POP_EXCEPT
    # 000124  RERAISE 1
    # 000126  POP_TOP
    # 000128  POP_EXCEPT
    # 000130  POP_TOP
    # 000132  POP_TOP
    # 000134  LOAD_CONST 0 (None)
    # 000136  RETURN_VALUE
    # 000138  LOAD_CONST 0 (None)
    # 000140  RETURN_VALUE
    # 000142  LOAD_FAST 1 (values)
    # 000144  GET_ITER
    # 000146  FOR_ITER 17 (to 182)
    # 000148  STORE_FAST 3 (value)
    # 000150  LOAD_GLOBAL 1 (NULL + use)
    # 000162  LOAD_FAST 3 (value)
    # 000164  PRECALL 1
    # 000168  CALL 1
    # 000178  POP_TOP
    # 000180  JUMP_BACKWARD 18 (to 146)
    # 000182  LOAD_CONST 0 (None)
    # 000184  RETURN_VALUE
    # 000186  PUSH_EXC_INFO
    # 000188  LOAD_GLOBAL 4 (ValueError)
    # 000200  CHECK_EXC_MATCH
    # 000202  POP_JUMP_FORWARD_IF_FALSE 19 (to 242)
    # 000204  POP_TOP
    # 000206  LOAD_GLOBAL 7 (NULL + handle)
    # 000218  LOAD_FAST 1 (values)
    # 000220  PRECALL 1
    # 000224  CALL 1
    # 000234  POP_TOP
    # 000236  POP_EXCEPT
    # 000238  LOAD_CONST 0 (None)
    # 000240  RETURN_VALUE
    # 000242  RERAISE 0
    # 000244  COPY 3
    # 000246  POP_EXCEPT
    # 000248  RERAISE 1
    # 000250  LOAD_CONST 0 (None)
    # 000252  RETURN_VALUE
    # exception table: 51 encoded bytes (validated)
    # exception bytes +0: 84 04 41 1d 00 88 24 38 03 ac 0c 41 1d 00 b8 04
    # exception bytes +16: 3c 07 bc 03 41 1d 00 bf 01 3c 07 c1 00 03 41 1d
    # exception bytes +32: 00 c1 07 14 41 1d 00 c1 1d 19 41 3a 03 c1 39 01
    # exception bytes +48: 41 3a 03
