# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.12, first line 3; 160 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  PUSH_NULL
    # 000006  LOAD_FAST 0 (action)
    # 000008  LOAD_CONST 1 (1)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  NOP
    # 000022  PUSH_NULL
    # 000024  LOAD_FAST 0 (action)
    # 000026  LOAD_CONST 2 (2)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  RETURN_CONST 0 (None)
    # 000040  PUSH_EXC_INFO
    # 000042  LOAD_GLOBAL 0 (LookupError)
    # 000052  CHECK_EXC_MATCH
    # 000054  POP_JUMP_IF_FALSE 11 (to 78)
    # 000056  POP_TOP
    # 000058  PUSH_NULL
    # 000060  LOAD_FAST 0 (action)
    # 000062  LOAD_CONST 3 (3)
    # 000064  CALL 1
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  RETURN_CONST 0 (None)
    # 000078  RERAISE 0
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # 000086  PUSH_EXC_INFO
    # 000088  NOP
    # 000090  PUSH_NULL
    # 000092  LOAD_FAST 0 (action)
    # 000094  LOAD_CONST 2 (2)
    # 000096  CALL 1
    # 000104  POP_TOP
    # 000106  RERAISE 0
    # 000108  PUSH_EXC_INFO
    # 000110  LOAD_GLOBAL 0 (LookupError)
    # 000120  CHECK_EXC_MATCH
    # 000122  POP_JUMP_IF_FALSE 11 (to 146)
    # 000124  POP_TOP
    # 000126  PUSH_NULL
    # 000128  LOAD_FAST 0 (action)
    # 000130  LOAD_CONST 3 (3)
    # 000132  CALL 1
    # 000140  POP_TOP
    # 000142  POP_EXCEPT
    # 000144  RERAISE 0
    # 000146  RERAISE 0
    # 000148  COPY 3
    # 000150  POP_EXCEPT
    # 000152  RERAISE 1
    # 000154  COPY 3
    # 000156  POP_EXCEPT
    # 000158  RERAISE 1
    # exception table: 53 encoded bytes (validated)
    # exception bytes +0: 82 08 2b 00 8b 08 14 00 94 11 28 03 a7 01 28 03
    # exception bytes +16: ab 01 41 0d 03 ad 08 36 04 b5 01 41 0d 03 b6 11
    # exception bytes +32: 41 0a 07 c1 07 02 41 0d 03 c1 09 01 41 0a 07 c1
    # exception bytes +48: 0a 03 41 0d 03
