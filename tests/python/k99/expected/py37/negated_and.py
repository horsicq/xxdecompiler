# INCOMPLETE Python module; marked fallback bodies are not recovered source
def round_sign(number, context):
    if not number and context.rounding != 3:
        result = number.copy_abs()
    else:
        result = number.copy_negate()
    return result
def mode(empty, value):
    if not empty and value:
        label = 'full'
    else:
        label = 'empty'
    return label
def not_identity(a, b, c):
    if a is not b and c:
        x = 1
    else:
        x = 2
    return x
def not_member(a, b, c):
    if not a and b not in c:
        x = 1
    else:
        x = 2
    return x
def three_terms(a, b, c):
    if not a and b or c:
        x = 1
    else:
        x = 2
    return x
def grouped(a, b, c):
    if not a and (b or c):
        x = 1
    else:
        x = 2
    return x
def in_loop(items, a, b):
    for item in items:
        if not a and b:
            x = item
            continue
        break
    return x
def retry_loop(a, b, c):
    # FALLBACK code object 8; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward conditional edge
    ...
    # CPython 3.7, first line 63; 30 code bytes
    # 000000  SETUP_LOOP 24 (to 26) | 000002  LOAD_FAST 2 (c) | 000004  POP_JUMP_IF_FALSE 24 (to 24) | 000006  LOAD_FAST 0 (a) | 000008  POP_JUMP_IF_TRUE 2 (to 2) | 000010  LOAD_FAST 1 (b) | 000012  POP_JUMP_IF_FALSE 2 (to 2) | 000014  LOAD_CONST 1 (1) | 000016  STORE_FAST 3 (x) | 000018  JUMP_ABSOLUTE 2 (to 2) | 000020  JUMP_ABSOLUTE 2 (to 2) | 000022  JUMP_ABSOLUTE 2 (to 2) | 000024  POP_BLOCK | 000026  LOAD_FAST 3 (x) | 000028  RETURN_VALUE | 
