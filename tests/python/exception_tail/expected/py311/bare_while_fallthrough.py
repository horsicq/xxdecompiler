# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, predicate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.11, first line 3; 134 code bytes
    # 000000  RESUME 0
    # 000002  PUSH_NULL
    # 000004  LOAD_FAST 1 (predicate)
    # 000006  PRECALL 0
    # 000010  CALL 0
    # 000020  POP_JUMP_FORWARD_IF_FALSE 54 (to 130)
    # 000022  NOP
    # 000024  PUSH_NULL
    # 000026  LOAD_FAST 0 (action)
    # 000028  LOAD_CONST 1 (1)
    # 000030  PRECALL 1
    # 000034  CALL 1
    # 000044  POP_TOP
    # 000046  JUMP_FORWARD 18 (to 84)
    # 000048  PUSH_EXC_INFO
    # 000050  POP_TOP
    # 000052  PUSH_NULL
    # 000054  LOAD_FAST 0 (action)
    # 000056  LOAD_CONST 2 (2)
    # 000058  PRECALL 1
    # 000062  CALL 1
    # 000072  POP_TOP
    # 000074  POP_EXCEPT
    # 000076  JUMP_FORWARD 3 (to 84)
    # 000078  COPY 3
    # 000080  POP_EXCEPT
    # 000082  RERAISE 1
    # 000084  PUSH_NULL
    # 000086  LOAD_FAST 0 (action)
    # 000088  LOAD_CONST 3 (3)
    # 000090  PRECALL 1
    # 000094  CALL 1
    # 000104  POP_TOP
    # 000106  PUSH_NULL
    # 000108  LOAD_FAST 1 (predicate)
    # 000110  PRECALL 0
    # 000114  CALL 0
    # 000124  POP_JUMP_BACKWARD_IF_TRUE 52 (to 22)
    # 000126  LOAD_CONST 0 (None)
    # 000128  RETURN_VALUE
    # 000130  LOAD_CONST 0 (None)
    # 000132  RETURN_VALUE
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 8c 0b 18 00 98 0d 27 03
