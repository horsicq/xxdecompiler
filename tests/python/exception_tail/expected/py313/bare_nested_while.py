# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.13, first line 3; 134 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (flag)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 19 (to 54)
    # 000016  NOP
    # 000018  NOP
    # 000020  LOAD_FAST 0 (action)
    # 000022  PUSH_NULL
    # 000024  CALL 0
    # 000032  POP_TOP
    # 000034  LOAD_FAST 1 (flag)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_FALSE 2 (to 52)
    # 000048  JUMP_BACKWARD 18 (to 16)
    # 000052  RETURN_CONST 0 (None)
    # 000054  RETURN_CONST 0 (None)
    # 000056  PUSH_EXC_INFO
    # 000058  LOAD_GLOBAL 0 (LookupError)
    # 000068  CHECK_EXC_MATCH
    # 000070  POP_JUMP_IF_FALSE 11 (to 96)
    # 000074  POP_TOP
    # 000076  LOAD_FAST 0 (action)
    # 000078  PUSH_NULL
    # 000080  LOAD_CONST 1 (1)
    # 000082  CALL 1
    # 000090  POP_TOP
    # 000092  POP_EXCEPT
    # 000094  JUMP_BACKWARD_NO_INTERRUPT 31 (to 34)
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # 000104  PUSH_EXC_INFO
    # 000106  POP_TOP
    # 000108  LOAD_FAST 0 (action)
    # 000110  PUSH_NULL
    # 000112  LOAD_CONST 2 (2)
    # 000114  CALL 1
    # 000122  POP_TOP
    # 000124  POP_EXCEPT
    # 000126  JUMP_BACKWARD_NO_INTERRUPT 47 (to 34)
    # 000128  COPY 3
    # 000130  POP_EXCEPT
    # 000132  RERAISE 1
    # exception table: 25 encoded bytes (validated)
    # exception bytes +0: 8a 07 1c 00 9c 12 31 03 ae 01 34 00 b0 01 31 03
    # exception bytes +16: b1 03 34 00 b4 0a 41 00 03
