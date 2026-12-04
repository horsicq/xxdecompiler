# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 3; 60 code bytes
    # 000000  SETUP_FINALLY 14 (to 30)
    # 000002  LOAD_GLOBAL 0 (action)
    # 000004  CALL_FUNCTION 0
    # 000006  POP_TOP
    # 000008  POP_BLOCK
    # 000010  LOAD_FAST 0 (flag)
    # 000012  POP_JUMP_IF_FALSE 11 (to 22)
    # 000014  LOAD_GLOBAL 1 (first)
    # 000016  CALL_FUNCTION 0
    # 000018  POP_TOP
    # 000020  JUMP_FORWARD 14 (to 50)
    # 000022  LOAD_GLOBAL 2 (second)
    # 000024  CALL_FUNCTION 0
    # 000026  POP_TOP
    # 000028  JUMP_FORWARD 10 (to 50)
    # 000030  LOAD_FAST 0 (flag)
    # 000032  POP_JUMP_IF_FALSE 21 (to 42)
    # 000034  LOAD_GLOBAL 1 (first)
    # 000036  CALL_FUNCTION 0
    # 000038  POP_TOP
    # 000040  RERAISE 0
    # 000042  LOAD_GLOBAL 2 (second)
    # 000044  CALL_FUNCTION 0
    # 000046  POP_TOP
    # 000048  RERAISE 0
    # 000050  LOAD_GLOBAL 3 (following)
    # 000052  CALL_FUNCTION 0
    # 000054  POP_TOP
    # 000056  LOAD_CONST 0 (None)
    # 000058  RETURN_VALUE
