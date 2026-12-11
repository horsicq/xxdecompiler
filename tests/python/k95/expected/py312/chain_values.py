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
    # CPython 3.12, first line 31; 68 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_GLOBAL 1 (NULL + report)
    # 000012  LOAD_FAST 1 (d)
    # 000014  COPY 1
    # 000016  POP_JUMP_IF_TRUE 20 (to 58)
    # 000018  POP_TOP
    # 000020  LOAD_CONST 1 (0)
    # 000022  LOAD_FAST 0 (c)
    # 000024  SWAP 2
    # 000026  COPY 2
    # 000028  COMPARE_OP 26 (<=)
    # 000032  COPY 1
    # 000034  POP_JUMP_IF_FALSE 9 (to 54)
    # 000036  POP_TOP
    # 000038  LOAD_CONST 2 (5)
    # 000040  COMPARE_OP 26 (<=)
    # 000044  CALL 1
    # 000052  RETURN_VALUE
    # 000054  SWAP 2
    # 000056  POP_TOP
    # 000058  CALL 1
    # 000066  RETURN_VALUE
