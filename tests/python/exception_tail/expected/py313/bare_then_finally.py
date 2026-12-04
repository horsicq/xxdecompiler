# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally exit marker requires P8 pending-exit recovery
    ...
    # CPython 3.13, first line 3; 112 code bytes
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
    # 000026  LOAD_CONST 3 (3)
    # 000028  CALL 1
    # 000036  POP_TOP
    # 000038  LOAD_FAST 0 (action)
    # 000040  PUSH_NULL
    # 000042  LOAD_CONST 4 (4)
    # 000044  CALL 1
    # 000052  POP_TOP
    # 000054  RETURN_CONST 0 (None)
    # 000056  PUSH_EXC_INFO
    # 000058  POP_TOP
    # 000060  LOAD_FAST 0 (action)
    # 000062  PUSH_NULL
    # 000064  LOAD_CONST 2 (2)
    # 000066  CALL 1
    # 000074  POP_TOP
    # 000076  POP_EXCEPT
    # 000078  JUMP_BACKWARD_NO_INTERRUPT 30 (to 20)
    # 000080  COPY 3
    # 000082  POP_EXCEPT
    # 000084  RERAISE 1
    # 000086  PUSH_EXC_INFO
    # 000088  LOAD_FAST 0 (action)
    # 000090  PUSH_NULL
    # 000092  LOAD_CONST 4 (4)
    # 000094  CALL 1
    # 000102  POP_TOP
    # 000104  RERAISE 0
    # 000106  COPY 3
    # 000108  POP_EXCEPT
    # 000110  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 08 1c 00 8b 08 2b 00 9c 0a 28 03 ab 0a 35 03
