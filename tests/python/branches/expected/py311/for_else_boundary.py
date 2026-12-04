# INCOMPLETE Python module; marked fallback bodies are not recovered source
def outer_break(rows, check):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # infinite-loop for/else tail lacks a proven outer break marker
    ...
    # CPython 3.11, first line 3; 70 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (rows)
    # 000006  GET_ITER
    # 000008  FOR_ITER 15 (to 40)
    # 000010  STORE_FAST 2 (row)
    # 000012  PUSH_NULL
    # 000014  LOAD_FAST 1 (check)
    # 000016  LOAD_FAST 2 (row)
    # 000018  PRECALL 1
    # 000022  CALL 1
    # 000032  POP_JUMP_FORWARD_IF_FALSE 2 (to 38)
    # 000034  POP_TOP
    # 000036  JUMP_FORWARD 13 (to 64)
    # 000038  JUMP_BACKWARD 16 (to 8)
    # 000040  PUSH_NULL
    # 000042  LOAD_FAST 1 (check)
    # 000044  LOAD_FAST 0 (rows)
    # 000046  PRECALL 1
    # 000050  CALL 1
    # 000060  POP_TOP
    # 000062  JUMP_BACKWARD 31 (to 2)
    # 000064  NOP
    # 000066  LOAD_FAST 0 (rows)
    # 000068  RETURN_VALUE
