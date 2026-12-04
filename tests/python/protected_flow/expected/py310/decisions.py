# INCOMPLETE Python module; marked fallback bodies are not recovered source
def guarded_choice(a, b, c, d, emit):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 4; 72 code bytes
    # 000000  SETUP_FINALLY 21 (to 44)
    # 000002  LOAD_FAST 0 (a)
    # 000004  POP_JUMP_IF_TRUE 7 (to 14)
    # 000006  LOAD_FAST 1 (b)
    # 000008  POP_JUMP_IF_TRUE 7 (to 14)
    # 000010  LOAD_FAST 2 (c)
    # 000012  POP_JUMP_IF_FALSE 19 (to 38)
    # 000014  LOAD_FAST 3 (d)
    # 000016  POP_JUMP_IF_FALSE 16 (to 32)
    # 000018  LOAD_FAST 4 (emit)
    # 000020  LOAD_FAST 0 (a)
    # 000022  CALL_FUNCTION 1
    # 000024  POP_TOP
    # 000026  POP_BLOCK
    # 000028  LOAD_FAST 2 (c)
    # 000030  RETURN_VALUE
    # 000032  POP_BLOCK
    # 000034  LOAD_FAST 2 (c)
    # 000036  RETURN_VALUE
    # 000038  POP_BLOCK
    # 000040  LOAD_FAST 2 (c)
    # 000042  RETURN_VALUE
    # 000044  DUP_TOP
    # 000046  LOAD_GLOBAL 0 (LookupError)
    # 000048  JUMP_IF_NOT_EXC_MATCH 35 (to 70)
    # 000050  POP_TOP
    # 000052  POP_TOP
    # 000054  POP_TOP
    # 000056  LOAD_FAST 4 (emit)
    # 000058  LOAD_FAST 1 (b)
    # 000060  CALL_FUNCTION 1
    # 000062  POP_TOP
    # 000064  POP_EXCEPT
    # 000066  LOAD_FAST 2 (c)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
def loop_guard(items, emit):
    for item in items:
        try:
            if (item.a or (item.b or item.c)) and item.d:
                emit(item)
            continue
        except LookupError:
            emit(None)
            continue
    return items
def protected_loop(items, emit):
    try:
        for item in items:
            if (item.a or (item.b or item.c)) and item.d:
                emit(item)
    except LookupError:
        emit(None)
    return items
def outside_guard(a, b, c, d, emit):
    if (a or (b or c)) and d:
        emit(a)
    try:
        emit(b)
    except LookupError:
        emit(c)
    return a
def handler_guard(a, b, c, d, emit):
    # FALLBACK code object 5; creation site recovered; body unavailable
    # legacy handler has cloned effectful continuations requiring exit provenance
    ...
    # CPython 3.10, first line 43; 72 code bytes
    # 000000  SETUP_FINALLY 7 (to 16)
    # 000002  LOAD_FAST 4 (emit)
    # 000004  LOAD_FAST 0 (a)
    # 000006  CALL_FUNCTION 1
    # 000008  POP_TOP
    # 000010  POP_BLOCK
    # 000012  LOAD_FAST 2 (c)
    # 000014  RETURN_VALUE
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 0 (LookupError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 35 (to 70)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 0 (a)
    # 000030  POP_JUMP_IF_TRUE 20 (to 40)
    # 000032  LOAD_FAST 1 (b)
    # 000034  POP_JUMP_IF_TRUE 20 (to 40)
    # 000036  LOAD_FAST 2 (c)
    # 000038  POP_JUMP_IF_FALSE 32 (to 64)
    # 000040  LOAD_FAST 3 (d)
    # 000042  POP_JUMP_IF_FALSE 29 (to 58)
    # 000044  LOAD_FAST 4 (emit)
    # 000046  LOAD_FAST 1 (b)
    # 000048  CALL_FUNCTION 1
    # 000050  POP_TOP
    # 000052  POP_EXCEPT
    # 000054  LOAD_FAST 2 (c)
    # 000056  RETURN_VALUE
    # 000058  POP_EXCEPT
    # 000060  LOAD_FAST 2 (c)
    # 000062  RETURN_VALUE
    # 000064  POP_EXCEPT
    # 000066  LOAD_FAST 2 (c)
    # 000068  RETURN_VALUE
    # 000070  RERAISE 0
