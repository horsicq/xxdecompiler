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
    # CPython 3.10, first line 31; 34 code bytes
    # 000000  LOAD_GLOBAL 0 (report)
    # 000002  LOAD_FAST 1 (d)
    # 000004  JUMP_IF_TRUE_OR_POP 15 (to 30)
    # 000006  LOAD_CONST 1 (0)
    # 000008  LOAD_FAST 0 (c)
    # 000010  DUP_TOP
    # 000012  ROT_THREE
    # 000014  COMPARE_OP 1 (<=)
    # 000016  JUMP_IF_FALSE_OR_POP 13 (to 26)
    # 000018  LOAD_CONST 2 (5)
    # 000020  COMPARE_OP 1 (<=)
    # 000022  CALL_FUNCTION 1
    # 000024  RETURN_VALUE
    # 000026  ROT_TWO
    # 000028  POP_TOP
    # 000030  CALL_FUNCTION 1
    # 000032  RETURN_VALUE
