# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer_break(rows, check):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: for-body latch/exit
    ...
    # CPython 3.10, first line 3; 38 code bytes
    # 000000  NOP
    # 000002  LOAD_FAST 0 (rows)
    # 000004  GET_ITER
    # 000006  FOR_ITER 10 (to 28)
    # 000008  STORE_FAST 2 (row)
    # 000010  LOAD_FAST 1 (check)
    # 000012  LOAD_FAST 2 (row)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_JUMP_IF_FALSE 13 (to 26)
    # 000018  POP_TOP
    # 000020  NOP
    # 000022  LOAD_FAST 0 (rows)
    # 000024  RETURN_VALUE
    # 000026  JUMP_ABSOLUTE 3 (to 6)
    # 000028  LOAD_FAST 1 (check)
    # 000030  LOAD_FAST 0 (rows)
    # 000032  CALL_FUNCTION 1
    # 000034  POP_TOP
    # 000036  JUMP_ABSOLUTE 0 (to 0)
