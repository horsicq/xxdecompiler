# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer_break(rows, check):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: for-body latch/exit
    ...
    # CPython 3.13, first line 3; 76 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (rows)
    # 000006  GET_ITER
    # 000008  FOR_ITER 20 (to 52)
    # 000012  STORE_FAST 2 (row)
    # 000014  LOAD_FAST 1 (check)
    # 000016  PUSH_NULL
    # 000018  LOAD_FAST 2 (row)
    # 000020  CALL 1
    # 000028  TO_BOOL
    # 000036  POP_JUMP_IF_TRUE 2 (to 44)
    # 000040  JUMP_BACKWARD 18 (to 8)
    # 000044  POP_TOP
    # 000046  NOP
    # 000048  LOAD_FAST 0 (rows)
    # 000050  RETURN_VALUE
    # 000052  END_FOR
    # 000054  POP_TOP
    # 000056  LOAD_FAST 1 (check)
    # 000058  PUSH_NULL
    # 000060  LOAD_FAST 0 (rows)
    # 000062  CALL 1
    # 000070  POP_TOP
    # 000072  JUMP_BACKWARD 37 (to 2)
