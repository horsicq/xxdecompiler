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
    # FALLBACK code object 7; creation site recovered; body unavailable
    # chained-comparison continuation exceeds a proven exit stub
    ...
    # CPython 3.13, first line 31; 88 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (report + NULL)
    # 000012  LOAD_FAST 1 (d)
    # 000014  COPY 1
    # 000016  TO_BOOL
    # 000024  POP_JUMP_IF_TRUE 25 (to 78)
    # 000028  POP_TOP
    # 000030  LOAD_CONST 1 (0)
    # 000032  LOAD_FAST 0 (c)
    # 000034  SWAP 2
    # 000036  COPY 2
    # 000038  COMPARE_OP 42 (<=)
    # 000042  COPY 1
    # 000044  TO_BOOL
    # 000052  POP_JUMP_IF_FALSE 9 (to 74)
    # 000056  POP_TOP
    # 000058  LOAD_CONST 2 (5)
    # 000060  COMPARE_OP 42 (<=)
    # 000064  CALL 1
    # 000072  RETURN_VALUE
    # 000074  SWAP 2
    # 000076  POP_TOP
    # 000078  CALL 1
    # 000086  RETURN_VALUE
