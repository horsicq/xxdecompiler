# INCOMPLETE Python module; marked fallback bodies are not recovered source
def acquire(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 5; 96 code bytes
    # 000000  SETUP_FINALLY 42 (to 86)
    # 000002  SETUP_FINALLY 14 (to 32)
    # 000004  LOAD_FAST 0 (value)
    # 000006  POP_JUMP_IF_FALSE 14 (to 28)
    # 000008  LOAD_GLOBAL 0 (use)
    # 000010  LOAD_FAST 0 (value)
    # 000012  CALL_FUNCTION 1
    # 000014  POP_BLOCK
    # 000016  POP_BLOCK
    # 000018  LOAD_GLOBAL 1 (cleanup)
    # 000020  LOAD_FAST 0 (value)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_TOP
    # 000026  RETURN_VALUE
    # 000028  POP_BLOCK
    # 000030  JUMP_FORWARD 13 (to 58)
    # 000032  DUP_TOP
    # 000034  LOAD_GLOBAL 2 (ValueError)
    # 000036  JUMP_IF_NOT_EXC_MATCH 28 (to 56)
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  LOAD_GLOBAL 3 (handle)
    # 000046  LOAD_FAST 0 (value)
    # 000048  CALL_FUNCTION 1
    # 000050  POP_TOP
    # 000052  POP_EXCEPT
    # 000054  JUMP_FORWARD 8 (to 72)
    # 000056  RERAISE 0
    # 000058  POP_BLOCK
    # 000060  LOAD_GLOBAL 1 (cleanup)
    # 000062  LOAD_FAST 0 (value)
    # 000064  CALL_FUNCTION 1
    # 000066  POP_TOP
    # 000068  LOAD_CONST 0 (None)
    # 000070  RETURN_VALUE
    # 000072  POP_BLOCK
    # 000074  LOAD_GLOBAL 1 (cleanup)
    # 000076  LOAD_FAST 0 (value)
    # 000078  CALL_FUNCTION 1
    # 000080  POP_TOP
    # 000082  LOAD_CONST 0 (None)
    # 000084  RETURN_VALUE
    # 000086  LOAD_GLOBAL 1 (cleanup)
    # 000088  LOAD_FAST 0 (value)
    # 000090  CALL_FUNCTION 1
    # 000092  POP_TOP
    # 000094  RERAISE 0
