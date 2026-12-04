# INCOMPLETE Python module; marked fallback bodies are not recovered source
def managed_guard(manager, a, b, c, d, emit):
    with manager:
        if a or (b or c):
            if d:
                emit(a)
    return b
def managed_loop(manager, items, emit):
    with manager:
        for item in items:
            if (item.a or (item.b or item.c)) and item.d:
                emit(item)
    return items
def final_guard(a, b, c, d, emit):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # finally suite crosses an unprotected effectful continuation
    ...
    # CPython 3.10, first line 19; 78 code bytes
    # 000000  SETUP_FINALLY 33 (to 68)
    # 000002  LOAD_FAST 0 (a)
    # 000004  POP_JUMP_IF_TRUE 7 (to 14)
    # 000006  LOAD_FAST 1 (b)
    # 000008  POP_JUMP_IF_TRUE 7 (to 14)
    # 000010  LOAD_FAST 2 (c)
    # 000012  POP_JUMP_IF_FALSE 27 (to 54)
    # 000014  LOAD_FAST 3 (d)
    # 000016  POP_JUMP_IF_FALSE 20 (to 40)
    # 000018  LOAD_FAST 4 (emit)
    # 000020  LOAD_FAST 0 (a)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_TOP
    # 000026  POP_BLOCK
    # 000028  LOAD_FAST 4 (emit)
    # 000030  LOAD_FAST 1 (b)
    # 000032  CALL_FUNCTION 1
    # 000034  POP_TOP
    # 000036  LOAD_FAST 2 (c)
    # 000038  RETURN_VALUE
    # 000040  POP_BLOCK
    # 000042  LOAD_FAST 4 (emit)
    # 000044  LOAD_FAST 1 (b)
    # 000046  CALL_FUNCTION 1
    # 000048  POP_TOP
    # 000050  LOAD_FAST 2 (c)
    # 000052  RETURN_VALUE
    # 000054  POP_BLOCK
    # 000056  LOAD_FAST 4 (emit)
    # 000058  LOAD_FAST 1 (b)
    # 000060  CALL_FUNCTION 1
    # 000062  POP_TOP
    # 000064  LOAD_FAST 2 (c)
    # 000066  RETURN_VALUE
    # 000068  LOAD_FAST 4 (emit)
    # 000070  LOAD_FAST 1 (b)
    # 000072  CALL_FUNCTION 1
    # 000074  POP_TOP
    # 000076  RERAISE 0
def final_loop(items, emit):
    try:
        for item in items:
            if (item.a or (item.b or item.c)) and item.d:
                emit(item)
    finally:
        emit(None)
    return items
