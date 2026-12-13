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
    # CPython 3.10, first line 17; 68 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  LOAD_FAST 0 (table)
    # 000004  LOAD_METHOD 0 (find)
    # 000006  LOAD_FAST 1 (wanted)
    # 000008  CALL_METHOD 1
    # 000010  POP_BLOCK
    # 000012  RETURN_VALUE
    # 000014  DUP_TOP
    # 000016  LOAD_GLOBAL 1 (ValueError)
    # 000018  JUMP_IF_NOT_EXC_MATCH 33 (to 66)
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  LOAD_FAST 0 (table)
    # 000028  LOAD_METHOD 2 (values)
    # 000030  CALL_METHOD 0
    # 000032  GET_ITER
    # 000034  FOR_ITER 14 (to 64)
    # 000036  STORE_FAST 2 (key)
    # 000038  LOAD_FAST 2 (key)
    # 000040  LOAD_ATTR 3 (name)
    # 000042  LOAD_FAST 1 (wanted)
    # 000044  IS_OP 0
    # 000046  POP_JUMP_IF_FALSE 31 (to 62)
    # 000048  LOAD_FAST 2 (key)
    # 000050  LOAD_ATTR 4 (slot)
    # 000052  ROT_TWO
    # 000054  POP_TOP
    # 000056  ROT_FOUR
    # 000058  POP_EXCEPT
    # 000060  RETURN_VALUE
    # 000062  JUMP_ABSOLUTE 17 (to 34)
    # 000064  RAISE_VARARGS 0
    # 000066  RERAISE 0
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
    # FALLBACK code object 7; creation site recovered; body unavailable
    # legacy protected branch contains cloned unprotected return-value evaluation
    ...
    # CPython 3.10, first line 59; 54 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 22 (to 50)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 11 (to 32)
    # 000010  LOAD_FAST 2 (item)
    # 000012  LOAD_FAST 1 (known)
    # 000014  CONTAINS_OP 0
    # 000016  POP_JUMP_IF_FALSE 14 (to 28)
    # 000018  LOAD_FAST 2 (item)
    # 000020  POP_BLOCK
    # 000022  ROT_TWO
    # 000024  POP_TOP
    # 000026  RETURN_VALUE
    # 000028  POP_BLOCK
    # 000030  JUMP_ABSOLUTE 2 (to 4)
    # 000032  DUP_TOP
    # 000034  LOAD_GLOBAL 0 (TypeError)
    # 000036  JUMP_IF_NOT_EXC_MATCH 24 (to 48)
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_TOP
    # 000044  POP_EXCEPT
    # 000046  JUMP_ABSOLUTE 2 (to 4)
    # 000048  RERAISE 0
    # 000050  LOAD_CONST 0 (None)
    # 000052  RETURN_VALUE
def first_above(items, limit):
    try:
        for item in items:
            if item > limit:
                return item
    except KeyError:
        pass
    return None
