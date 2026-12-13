# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_known(items, known):
    try:
        for item in items:
            if item in known:
                return item
    except KeyError:
        pass
    return None
def lookup_fallback(table, wanted):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.12, first line 17; 168 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_ATTR 1 (NULL|self + find)
    # 000026  LOAD_FAST 1 (wanted)
    # 000028  CALL 1
    # 000036  RETURN_VALUE
    # 000038  PUSH_EXC_INFO
    # 000040  LOAD_GLOBAL 2 (ValueError)
    # 000050  CHECK_EXC_MATCH
    # 000052  POP_JUMP_IF_FALSE 53 (to 160)
    # 000054  POP_TOP
    # 000056  LOAD_FAST 0 (table)
    # 000058  LOAD_ATTR 5 (NULL|self + values)
    # 000078  CALL 0
    # 000086  GET_ITER
    # 000088  FOR_ITER 32 (to 156)
    # 000092  STORE_FAST 2 (key)
    # 000094  LOAD_FAST 2 (key)
    # 000096  LOAD_ATTR 6 (name)
    # 000116  LOAD_FAST 1 (wanted)
    # 000118  IS_OP 0
    # 000120  POP_JUMP_IF_TRUE 1 (to 124)
    # 000122  JUMP_BACKWARD 18 (to 88)
    # 000124  LOAD_FAST 2 (key)
    # 000126  LOAD_ATTR 8 (slot)
    # 000146  SWAP 2
    # 000148  POP_TOP
    # 000150  SWAP 2
    # 000152  POP_EXCEPT
    # 000154  RETURN_VALUE
    # 000156  END_FOR
    # 000158  RAISE_VARARGS 0
    # 000160  RERAISE 0
    # 000162  COPY 3
    # 000164  POP_EXCEPT
    # 000166  RERAISE 1
    # exception table: 20 encoded bytes (validated)
    # exception bytes +0: 82 10 13 00 93 2a 41 11 03 be 0e 41 11 03 c1 0e
    # exception bytes +16: 03 41 11 03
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
    return None
