# INCOMPLETE Python module; marked fallback bodies are not recovered source
def guarded_choice(a, b, c, d, emit):
    try:
        if (a or (b or c)) and d:
            emit(a)
    except LookupError:
        emit(b)
    return c
def loop_guard(items, emit):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.13, first line 13; 236 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 84 (to 178)
    # 000010  STORE_FAST 2 (item)
    # 000012  NOP
    # 000014  LOAD_FAST 2 (item)
    # 000016  LOAD_ATTR 0 (a)
    # 000036  TO_BOOL
    # 000044  POP_JUMP_IF_TRUE 34 (to 116)
    # 000048  LOAD_FAST 2 (item)
    # 000050  LOAD_ATTR 2 (b)
    # 000070  TO_BOOL
    # 000078  POP_JUMP_IF_TRUE 17 (to 116)
    # 000082  LOAD_FAST 2 (item)
    # 000084  LOAD_ATTR 4 (c)
    # 000104  TO_BOOL
    # 000112  POP_JUMP_IF_FALSE 29 (to 174)
    # 000116  LOAD_FAST 2 (item)
    # 000118  LOAD_ATTR 6 (d)
    # 000138  TO_BOOL
    # 000146  POP_JUMP_IF_FALSE 10 (to 170)
    # 000150  LOAD_FAST 1 (emit)
    # 000152  PUSH_NULL
    # 000154  LOAD_FAST 2 (item)
    # 000156  CALL 1
    # 000164  POP_TOP
    # 000166  JUMP_BACKWARD 82 (to 6)
    # 000170  JUMP_BACKWARD 84 (to 6)
    # 000174  JUMP_BACKWARD 86 (to 6)
    # 000178  END_FOR
    # 000180  POP_TOP
    # 000182  LOAD_FAST 0 (items)
    # 000184  RETURN_VALUE
    # 000186  PUSH_EXC_INFO
    # 000188  LOAD_GLOBAL 8 (LookupError)
    # 000198  CHECK_EXC_MATCH
    # 000200  POP_JUMP_IF_FALSE 12 (to 228)
    # 000204  POP_TOP
    # 000206  LOAD_FAST 1 (emit)
    # 000208  PUSH_NULL
    # 000210  LOAD_CONST 0 (None)
    # 000212  CALL 1
    # 000220  POP_TOP
    # 000222  POP_EXCEPT
    # 000224  JUMP_BACKWARD 111 (to 6)
    # 000228  RERAISE 0
    # 000230  COPY 3
    # 000232  POP_EXCEPT
    # 000234  RERAISE 1
    # exception table: 18 encoded bytes (validated)
    # exception bytes +0: 87 41 0c 41 1d 02 c1 1d 12 41 33 05 c1 32 01 41
    # exception bytes +16: 33 05
def protected_loop(items, emit):
    try:
        for item in items:
            if item.a or (item.b or item.c):
                if item.d:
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
    try:
        emit(a)
    except LookupError:
        if (a or (b or c)) and d:
            emit(b)
    return c
