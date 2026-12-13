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
    # FALLBACK code object 6; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.6, first line 46; 28 code bytes
    # 000000  LOAD_FAST 0 (a) | 000002  UNARY_NOT | 000004  POP_JUMP_IF_FALSE 20 (to 20) | 000006  LOAD_FAST 1 (b) | 000008  POP_JUMP_IF_TRUE 14 (to 14) | 000010  LOAD_FAST 2 (c) | 000012  POP_JUMP_IF_FALSE 20 (to 20) | 000014  LOAD_CONST 1 (1) | 000016  STORE_FAST 3 (x) | 000018  JUMP_FORWARD 4 (to 24) | 000020  LOAD_CONST 2 (2) | 000022  STORE_FAST 3 (x) | 000024  LOAD_FAST 3 (x) | 000026  RETURN_VALUE | 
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
    # CPython 3.6, first line 63; 32 code bytes
    # 000000  SETUP_LOOP 26 (to 28) | 000002  LOAD_FAST 2 (c) | 000004  POP_JUMP_IF_FALSE 26 (to 26) | 000006  LOAD_FAST 0 (a) | 000008  UNARY_NOT | 000010  POP_JUMP_IF_FALSE 2 (to 2) | 000012  LOAD_FAST 1 (b) | 000014  POP_JUMP_IF_FALSE 2 (to 2) | 000016  LOAD_CONST 1 (1) | 000018  STORE_FAST 3 (x) | 000020  JUMP_ABSOLUTE 2 (to 2) | 000022  JUMP_ABSOLUTE 2 (to 2) | 000024  JUMP_ABSOLUTE 2 (to 2) | 000026  POP_BLOCK | 000028  LOAD_FAST 3 (x) | 000030  RETURN_VALUE | 
