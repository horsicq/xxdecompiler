# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(items, flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 3; 82 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 33 (to 72)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 23 (to 56)
    # 000010  LOAD_FAST 1 (flag)
    # 000012  POP_JUMP_IF_FALSE 16 (to 32)
    # 000014  POP_BLOCK
    # 000016  LOAD_FAST 1 (flag)
    # 000018  POP_JUMP_IF_FALSE 14 (to 28)
    # 000020  LOAD_GLOBAL 0 (cleanup)
    # 000022  LOAD_FAST 2 (item)
    # 000024  CALL_FUNCTION 1
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  JUMP_FORWARD 20 (to 72)
    # 000032  LOAD_GLOBAL 1 (action)
    # 000034  LOAD_FAST 2 (item)
    # 000036  CALL_FUNCTION 1
    # 000038  POP_TOP
    # 000040  POP_BLOCK
    # 000042  LOAD_FAST 1 (flag)
    # 000044  POP_JUMP_IF_FALSE 27 (to 54)
    # 000046  LOAD_GLOBAL 0 (cleanup)
    # 000048  LOAD_FAST 2 (item)
    # 000050  CALL_FUNCTION 1
    # 000052  POP_TOP
    # 000054  JUMP_ABSOLUTE 2 (to 4)
    # 000056  LOAD_FAST 1 (flag)
    # 000058  POP_JUMP_IF_FALSE 35 (to 70)
    # 000060  LOAD_GLOBAL 0 (cleanup)
    # 000062  LOAD_FAST 2 (item)
    # 000064  CALL_FUNCTION 1
    # 000066  POP_TOP
    # 000068  RERAISE 0
    # 000070  RERAISE 0
    # 000072  LOAD_GLOBAL 2 (following)
    # 000074  CALL_FUNCTION 0
    # 000076  POP_TOP
    # 000078  LOAD_CONST 0 (None)
    # 000080  RETURN_VALUE
