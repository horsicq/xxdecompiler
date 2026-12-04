# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit(manager, values, enabled):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.12, first line 5; 210 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 2 (enabled)
    # 000004  POP_JUMP_IF_FALSE 63 (to 132)
    # 000006  NOP
    # 000008  LOAD_FAST 0 (manager)
    # 000010  POP_JUMP_IF_NONE 41 (to 94)
    # 000012  LOAD_FAST 0 (manager)
    # 000014  BEFORE_WITH
    # 000016  POP_TOP
    # 000018  LOAD_FAST 1 (values)
    # 000020  GET_ITER
    # 000022  FOR_ITER 13 (to 52)
    # 000026  STORE_FAST 3 (value)
    # 000028  LOAD_GLOBAL 1 (NULL + use)
    # 000038  LOAD_FAST 3 (value)
    # 000040  CALL 1
    # 000048  POP_TOP
    # 000050  JUMP_BACKWARD 15 (to 22)
    # 000052  END_FOR
    # 000054  LOAD_GLOBAL 3 (NULL + finish)
    # 000064  LOAD_FAST 1 (values)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  LOAD_CONST 0 (None)
    # 000078  LOAD_CONST 0 (None)
    # 000080  LOAD_CONST 0 (None)
    # 000082  CALL 2
    # 000090  POP_TOP
    # 000092  RETURN_CONST 0 (None)
    # 000094  LOAD_FAST 1 (values)
    # 000096  GET_ITER
    # 000098  FOR_ITER 13 (to 128)
    # 000102  STORE_FAST 3 (value)
    # 000104  LOAD_GLOBAL 1 (NULL + use)
    # 000114  LOAD_FAST 3 (value)
    # 000116  CALL 1
    # 000124  POP_TOP
    # 000126  JUMP_BACKWARD 15 (to 98)
    # 000128  END_FOR
    # 000130  RETURN_CONST 0 (None)
    # 000132  RETURN_CONST 0 (None)
    # 000134  PUSH_EXC_INFO
    # 000136  WITH_EXCEPT_START
    # 000138  POP_JUMP_IF_TRUE 1 (to 142)
    # 000140  RERAISE 2
    # 000142  POP_TOP
    # 000144  POP_EXCEPT
    # 000146  POP_TOP
    # 000148  POP_TOP
    # 000150  RETURN_CONST 0 (None)
    # 000152  COPY 3
    # 000154  POP_EXCEPT
    # 000156  RERAISE 1
    # 000158  PUSH_EXC_INFO
    # 000160  LOAD_GLOBAL 4 (ValueError)
    # 000170  CHECK_EXC_MATCH
    # 000172  POP_JUMP_IF_FALSE 14 (to 202)
    # 000174  POP_TOP
    # 000176  LOAD_GLOBAL 7 (NULL + handle)
    # 000186  LOAD_FAST 1 (values)
    # 000188  CALL 1
    # 000196  POP_TOP
    # 000198  POP_EXCEPT
    # 000200  RETURN_CONST 0 (None)
    # 000202  RERAISE 0
    # 000204  COPY 3
    # 000206  POP_EXCEPT
    # 000208  RERAISE 1
    # exception table: 50 encoded bytes (validated)
    # exception bytes +0: 84 04 41 0f 00 88 1e 41 03 03 a6 08 41 0f 00 af
    # exception bytes +16: 12 41 0f 00 c1 03 05 41 0c 07 c1 08 03 41 0f 00
    # exception bytes +32: c1 0c 03 41 0f 00 c1 0f 14 41 26 03 c1 25 01 41
    # exception bytes +48: 26 03
