# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally copy effects, execution count or pending exit are not proven
    ...
    # CPython 3.13, first line 3; 164 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (action)
    # 000006  PUSH_NULL
    # 000008  LOAD_CONST 1 (1)
    # 000010  CALL 1
    # 000018  POP_TOP
    # 000020  NOP
    # 000022  LOAD_FAST 0 (action)
    # 000024  PUSH_NULL
    # 000026  LOAD_CONST 2 (2)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  RETURN_CONST 0 (None)
    # 000040  PUSH_EXC_INFO
    # 000042  LOAD_GLOBAL 0 (LookupError)
    # 000052  CHECK_EXC_MATCH
    # 000054  POP_JUMP_IF_FALSE 11 (to 80)
    # 000058  POP_TOP
    # 000060  LOAD_FAST 0 (action)
    # 000062  PUSH_NULL
    # 000064  LOAD_CONST 3 (3)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  RETURN_CONST 0 (None)
    # 000080  RERAISE 0
    # 000082  COPY 3
    # 000084  POP_EXCEPT
    # 000086  RERAISE 1
    # 000088  PUSH_EXC_INFO
    # 000090  NOP
    # 000092  LOAD_FAST 0 (action)
    # 000094  PUSH_NULL
    # 000096  LOAD_CONST 2 (2)
    # 000098  CALL 1
    # 000106  POP_TOP
    # 000108  RERAISE 0
    # 000110  PUSH_EXC_INFO
    # 000112  LOAD_GLOBAL 0 (LookupError)
    # 000122  CHECK_EXC_MATCH
    # 000124  POP_JUMP_IF_FALSE 11 (to 150)
    # 000128  POP_TOP
    # 000130  LOAD_FAST 0 (action)
    # 000132  PUSH_NULL
    # 000134  LOAD_CONST 3 (3)
    # 000136  CALL 1
    # 000144  POP_TOP
    # 000146  POP_EXCEPT
    # 000148  RERAISE 0
    # 000150  RERAISE 0
    # 000152  COPY 3
    # 000154  POP_EXCEPT
    # 000156  RERAISE 1
    # 000158  COPY 3
    # 000160  POP_EXCEPT
    # 000162  RERAISE 1
    # exception table: 53 encoded bytes (validated)
    # exception bytes +0: 82 08 2c 00 8b 08 14 00 94 12 29 03 a8 01 29 03
    # exception bytes +16: ac 01 41 0f 03 ae 08 37 04 b6 01 41 0f 03 b7 12
    # exception bytes +32: 41 0c 07 c1 09 02 41 0f 03 c1 0b 01 41 0c 07 c1
    # exception bytes +48: 0c 03 41 0f 03
