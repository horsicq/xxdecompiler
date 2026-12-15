# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K95 fixture: a chained comparison as the last operand of a value and/or.'
def is_scalar(point):
    return 0 <= point <= 55295 or 57344 <= point <= 1114111
def is_hex(c):
    return c.isdigit() or (65 <= ord(c) <= 70 or 97 <= ord(c) <= 102)
def ranged(c, enabled):
    return enabled and 0 <= c <= 5
def stored(c, enabled):
    found = enabled or 0 <= c <= 5
    return found
def nested(c, d, e):
    return d or e and 0 <= c <= 5
def control_first(c):
    return 0 <= c <= 5 or c == 9
def near_call(c, d):
    'Near miss: the join continues with a call, not a copied exit.'
    # FALLBACK code object 7; creation site recovered; body unavailable
    # chained-comparison continuation exceeds a proven exit stub
    ...
    # CPython 3.14, first line 31; 92 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (report + NULL)
    # 000012  LOAD_FAST 1 (d)
    # 000014  COPY 1
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_TRUE 27 (to 82)
    # 000028  NOT_TAKEN
    # 000030  POP_TOP
    # 000032  LOAD_SMALL_INT 0
    # 000034  LOAD_FAST 0 (c)
    # 000036  SWAP 2
    # 000038  COPY 2
    # 000040  COMPARE_OP 42 (<=)
    # 000044  COPY 1
    # 000046  TO_BOOL
    # 000054  POP_JUMP_IF_FALSE 10 (to 78)
    # 000058  NOT_TAKEN
    # 000060  POP_TOP
    # 000062  LOAD_SMALL_INT 5
    # 000064  COMPARE_OP 42 (<=)
    # 000068  CALL 1
    # 000076  RETURN_VALUE
    # 000078  SWAP 2
    # 000080  POP_TOP
    # 000082  CALL 1
    # 000090  RETURN_VALUE
