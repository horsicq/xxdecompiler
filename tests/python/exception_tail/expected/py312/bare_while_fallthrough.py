# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, predicate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # bare-handler loop exit scheduling requires provenance
    ...
    # CPython 3.12, first line 3; 100 code bytes
    # 000000  RESUME 0
    # 000002  PUSH_NULL
    # 000004  LOAD_FAST 1 (predicate)
    # 000006  CALL 0
    # 000014  POP_JUMP_IF_FALSE 26 (to 68)
    # 000016  NOP
    # 000018  PUSH_NULL
    # 000020  LOAD_FAST 0 (action)
    # 000022  LOAD_CONST 1 (1)
    # 000024  CALL 1
    # 000032  POP_TOP
    # 000034  PUSH_NULL
    # 000036  LOAD_FAST 0 (action)
    # 000038  LOAD_CONST 3 (3)
    # 000040  CALL 1
    # 000048  POP_TOP
    # 000050  PUSH_NULL
    # 000052  LOAD_FAST 1 (predicate)
    # 000054  CALL 0
    # 000062  POP_JUMP_IF_FALSE 1 (to 66)
    # 000064  JUMP_BACKWARD 25 (to 16)
    # 000066  RETURN_CONST 0 (None)
    # 000068  RETURN_CONST 0 (None)
    # 000070  PUSH_EXC_INFO
    # 000072  POP_TOP
    # 000074  PUSH_NULL
    # 000076  LOAD_FAST 0 (action)
    # 000078  LOAD_CONST 2 (2)
    # 000080  CALL 1
    # 000088  POP_TOP
    # 000090  POP_EXCEPT
    # 000092  JUMP_BACKWARD 30 (to 34)
    # 000094  COPY 3
    # 000096  POP_EXCEPT
    # 000098  RERAISE 1
    # exception table: 8 encoded bytes (validated)
    # exception bytes +0: 89 08 23 00 a3 0a 2f 03
