# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, predicate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.13, first line 3; 122 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 1 (predicate)
    # 000004  PUSH_NULL
    # 000006  CALL 0
    # 000014  TO_BOOL
    # 000022  POP_JUMP_IF_FALSE 32 (to 90)
    # 000026  NOP
    # 000028  LOAD_FAST 0 (action)
    # 000030  PUSH_NULL
    # 000032  LOAD_CONST 1 (1)
    # 000034  CALL 1
    # 000042  POP_TOP
    # 000044  LOAD_FAST 0 (action)
    # 000046  PUSH_NULL
    # 000048  LOAD_CONST 3 (3)
    # 000050  CALL 1
    # 000058  POP_TOP
    # 000060  LOAD_FAST 1 (predicate)
    # 000062  PUSH_NULL
    # 000064  CALL 0
    # 000072  TO_BOOL
    # 000080  POP_JUMP_IF_FALSE 2 (to 88)
    # 000084  JUMP_BACKWARD 31 (to 26)
    # 000088  RETURN_CONST 0 (None)
    # 000090  RETURN_CONST 0 (None)
    # 000092  PUSH_EXC_INFO
    # 000094  POP_TOP
    # 000096  LOAD_FAST 0 (action)
    # 000098  PUSH_NULL
    # 000100  LOAD_CONST 2 (2)
    # 000102  CALL 1
    # 000110  POP_TOP
    # 000112  POP_EXCEPT
    # 000114  JUMP_BACKWARD_NO_INTERRUPT 36 (to 44)
    # 000116  COPY 3
    # 000118  POP_EXCEPT
    # 000120  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 8e 08 2e 00 ae 0a 3a 03
