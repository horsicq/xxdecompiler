# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 3; 96 code bytes
    # 000000  SETUP_FINALLY 27 (to 56)
    # 000002  LOAD_FAST 0 (action)
    # 000004  LOAD_CONST 1 (1)
    # 000006  CALL_FUNCTION 1
    # 000008  POP_TOP
    # 000010  POP_BLOCK
    # 000012  SETUP_FINALLY 7 (to 28)
    # 000014  LOAD_FAST 0 (action)
    # 000016  LOAD_CONST 2 (2)
    # 000018  CALL_FUNCTION 1
    # 000020  POP_TOP
    # 000022  POP_BLOCK
    # 000024  LOAD_CONST 0 (None)
    # 000026  RETURN_VALUE
    # 000028  DUP_TOP
    # 000030  LOAD_GLOBAL 0 (LookupError)
    # 000032  JUMP_IF_NOT_EXC_MATCH 27 (to 54)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  LOAD_FAST 0 (action)
    # 000042  LOAD_CONST 3 (3)
    # 000044  CALL_FUNCTION 1
    # 000046  POP_TOP
    # 000048  POP_EXCEPT
    # 000050  LOAD_CONST 0 (None)
    # 000052  RETURN_VALUE
    # 000054  RERAISE 0
    # 000056  SETUP_FINALLY 6 (to 70)
    # 000058  LOAD_FAST 0 (action)
    # 000060  LOAD_CONST 2 (2)
    # 000062  CALL_FUNCTION 1
    # 000064  POP_TOP
    # 000066  POP_BLOCK
    # 000068  RERAISE 0
    # 000070  DUP_TOP
    # 000072  LOAD_GLOBAL 0 (LookupError)
    # 000074  JUMP_IF_NOT_EXC_MATCH 47 (to 94)
    # 000076  POP_TOP
    # 000078  POP_TOP
    # 000080  POP_TOP
    # 000082  LOAD_FAST 0 (action)
    # 000084  LOAD_CONST 3 (3)
    # 000086  CALL_FUNCTION 1
    # 000088  POP_TOP
    # 000090  POP_EXCEPT
    # 000092  RERAISE 0
    # 000094  RERAISE 0
