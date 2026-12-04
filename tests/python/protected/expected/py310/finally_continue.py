# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 3; 80 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 32 (to 70)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 22 (to 54)
    # 000010  LOAD_FAST 1 (flag)
    # 000012  POP_JUMP_IF_FALSE 15 (to 30)
    # 000014  POP_BLOCK
    # 000016  LOAD_FAST 1 (flag)
    # 000018  POP_JUMP_IF_FALSE 14 (to 28)
    # 000020  LOAD_GLOBAL 0 (cleanup)
    # 000022  LOAD_FAST 2 (item)
    # 000024  CALL_FUNCTION 1
    # 000026  POP_TOP
    # 000028  JUMP_ABSOLUTE 2 (to 4)
    # 000030  LOAD_GLOBAL 1 (action)
    # 000032  LOAD_FAST 2 (item)
    # 000034  CALL_FUNCTION 1
    # 000036  POP_TOP
    # 000038  POP_BLOCK
    # 000040  LOAD_FAST 1 (flag)
    # 000042  POP_JUMP_IF_FALSE 26 (to 52)
    # 000044  LOAD_GLOBAL 0 (cleanup)
    # 000046  LOAD_FAST 2 (item)
    # 000048  CALL_FUNCTION 1
    # 000050  POP_TOP
    # 000052  JUMP_ABSOLUTE 2 (to 4)
    # 000054  LOAD_FAST 1 (flag)
    # 000056  POP_JUMP_IF_FALSE 34 (to 68)
    # 000058  LOAD_GLOBAL 0 (cleanup)
    # 000060  LOAD_FAST 2 (item)
    # 000062  CALL_FUNCTION 1
    # 000064  POP_TOP
    # 000066  RERAISE 0
    # 000068  RERAISE 0
    # 000070  LOAD_GLOBAL 2 (following)
    # 000072  CALL_FUNCTION 0
    # 000074  POP_TOP
    # 000076  LOAD_CONST 0 (None)
    # 000078  RETURN_VALUE
