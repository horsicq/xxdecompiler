# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_known(items, known):
    try:
        for item in items:
            if item in known:
                return item
    except KeyError:
        pass
def lookup_fallback(table, wanted):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 17; 176 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_ATTR 1 (find + NULL|self)
    # 000026  LOAD_FAST 1 (wanted)
    # 000028  CALL 1
    # 000036  RETURN_VALUE
    # 000038  PUSH_EXC_INFO
    # 000040  LOAD_GLOBAL 2 (ValueError)
    # 000050  CHECK_EXC_MATCH
    # 000052  POP_JUMP_IF_FALSE 56 (to 168)
    # 000056  POP_TOP
    # 000058  LOAD_FAST 0 (table)
    # 000060  LOAD_ATTR 5 (values + NULL|self)
    # 000080  CALL 0
    # 000088  GET_ITER
    # 000090  FOR_ITER 34 (to 162)
    # 000094  STORE_FAST 2 (key)
    # 000096  LOAD_FAST 2 (key)
    # 000098  LOAD_ATTR 6 (name)
    # 000118  LOAD_FAST 1 (wanted)
    # 000120  IS_OP 0
    # 000122  POP_JUMP_IF_TRUE 2 (to 130)
    # 000126  JUMP_BACKWARD 20 (to 90)
    # 000130  LOAD_FAST 2 (key)
    # 000132  LOAD_ATTR 8 (slot)
    # 000152  SWAP 2
    # 000154  POP_TOP
    # 000156  SWAP 2
    # 000158  POP_EXCEPT
    # 000160  RETURN_VALUE
    # 000162  END_FOR
    # 000164  POP_TOP
    # 000166  RAISE_VARARGS 0
    # 000168  RERAISE 0
    # 000170  COPY 3
    # 000172  POP_EXCEPT
    # 000174  RERAISE 1
    # exception table: 21 encoded bytes (validated)
    # exception bytes +0: 82 10 13 00 93 2a 41 15 03 c1 01 0e 41 15 03 c1
    # exception bytes +16: 11 04 41 15 03
def guarded_append(lock, items, seen):
    with lock:
        for item in items:
            if item not in seen:
                seen.append(item)
                break
def protected_body(items, known, out):
    for item in items:
        if item in known:
            try:
                out.append(item)
            except KeyError:
                return None
def copy_pairs(memo, first, second):
    result = [value for value in second]
    try:
        return memo[id(first)]
    except KeyError:
        pass
    for (left, right) in zip(first, second):
        if left is not right:
            result = tuple(result)
            break
    else:
        result = first
        return result
    return result
def in_try_body(items, known):
    for item in items:
        try:
            if item in known:
                return item
        except TypeError:
            continue
def first_above(items, limit):
    try:
        for item in items:
            if item > limit:
                return item
    except KeyError:
        pass
