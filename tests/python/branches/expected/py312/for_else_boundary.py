# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer_break(rows, check):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: for-body latch/exit
    ...
    # CPython 3.12, first line 3; 60 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (rows)
    # 000006  GET_ITER
    # 000008  FOR_ITER 14 (to 40)
    # 000012  STORE_FAST 2 (row)
    # 000014  PUSH_NULL
    # 000016  LOAD_FAST 1 (check)
    # 000018  LOAD_FAST 2 (row)
    # 000020  CALL 1
    # 000028  POP_JUMP_IF_TRUE 1 (to 32)
    # 000030  JUMP_BACKWARD 12 (to 8)
    # 000032  POP_TOP
    # 000034  NOP
    # 000036  LOAD_FAST 0 (rows)
    # 000038  RETURN_VALUE
    # 000040  END_FOR
    # 000042  PUSH_NULL
    # 000044  LOAD_FAST 1 (check)
    # 000046  LOAD_FAST 0 (rows)
    # 000048  CALL 1
    # 000056  POP_TOP
    # 000058  JUMP_BACKWARD 29 (to 2)
