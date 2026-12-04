# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy bare-handler loop boundary is not proven
    ...
    # CPython 3.10, first line 3; 76 code bytes
    # 000000  LOAD_FAST 1 (flag)
    # 000002  POP_JUMP_IF_FALSE 36 (to 72)
    # 000004  SETUP_FINALLY 21 (to 48)
    # 000006  SETUP_FINALLY 5 (to 18)
    # 000008  LOAD_FAST 0 (action)
    # 000010  CALL_FUNCTION 0
    # 000012  POP_TOP
    # 000014  POP_BLOCK
    # 000016  JUMP_FORWARD 13 (to 44)
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 0 (LookupError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 21 (to 42)
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  LOAD_FAST 0 (action)
    # 000032  LOAD_CONST 1 (1)
    # 000034  CALL_FUNCTION 1
    # 000036  POP_TOP
    # 000038  POP_EXCEPT
    # 000040  JUMP_FORWARD 1 (to 44)
    # 000042  RERAISE 0
    # 000044  POP_BLOCK
    # 000046  JUMP_FORWARD 8 (to 64)
    # 000048  POP_TOP
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  LOAD_FAST 0 (action)
    # 000056  LOAD_CONST 2 (2)
    # 000058  CALL_FUNCTION 1
    # 000060  POP_TOP
    # 000062  POP_EXCEPT
    # 000064  LOAD_FAST 1 (flag)
    # 000066  POP_JUMP_IF_TRUE 2 (to 4)
    # 000068  LOAD_CONST 0 (None)
    # 000070  RETURN_VALUE
    # 000072  LOAD_CONST 0 (None)
    # 000074  RETURN_VALUE
