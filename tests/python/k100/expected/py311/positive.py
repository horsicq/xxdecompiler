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
    # CPython 3.11, first line 17; 162 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_METHOD 0 (find)
    # 000028  LOAD_FAST 1 (wanted)
    # 000030  PRECALL 1
    # 000034  CALL 1
    # 000044  RETURN_VALUE
    # 000046  PUSH_EXC_INFO
    # 000048  LOAD_GLOBAL 2 (ValueError)
    # 000060  CHECK_EXC_MATCH
    # 000062  POP_JUMP_FORWARD_IF_FALSE 45 (to 154)
    # 000064  POP_TOP
    # 000066  LOAD_FAST 0 (table)
    # 000068  LOAD_METHOD 2 (values)
    # 000090  PRECALL 0
    # 000094  CALL 0
    # 000104  GET_ITER
    # 000106  FOR_ITER 22 (to 152)
    # 000108  STORE_FAST 2 (key)
    # 000110  LOAD_FAST 2 (key)
    # 000112  LOAD_ATTR 3 (name)
    # 000122  LOAD_FAST 1 (wanted)
    # 000124  IS_OP 0
    # 000126  POP_JUMP_FORWARD_IF_FALSE 11 (to 150)
    # 000128  LOAD_FAST 2 (key)
    # 000130  LOAD_ATTR 4 (slot)
    # 000140  SWAP 2
    # 000142  POP_TOP
    # 000144  SWAP 2
    # 000146  POP_EXCEPT
    # 000148  RETURN_VALUE
    # 000150  JUMP_BACKWARD 23 (to 106)
    # 000152  RAISE_VARARGS 0
    # 000154  RERAISE 0
    # 000156  COPY 3
    # 000158  POP_EXCEPT
    # 000160  RERAISE 1
    # exception table: 15 encoded bytes (validated)
    # exception bytes +0: 82 14 17 00 97 32 41 0e 03 c1 0b 03 41 0e 03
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
def in_try_body(items, known):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.11, first line 59; 66 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (items)
    # 000004  GET_ITER
    # 000006  FOR_ITER 27 (to 62)
    # 000008  STORE_FAST 2 (item)
    # 000010  NOP
    # 000012  LOAD_FAST 2 (item)
    # 000014  LOAD_FAST 1 (known)
    # 000016  CONTAINS_OP 0
    # 000018  POP_JUMP_FORWARD_IF_FALSE 4 (to 28)
    # 000020  LOAD_FAST 2 (item)
    # 000022  SWAP 2
    # 000024  POP_TOP
    # 000026  RETURN_VALUE
    # 000028  JUMP_BACKWARD 12 (to 6)
    # 000030  PUSH_EXC_INFO
    # 000032  LOAD_GLOBAL 0 (TypeError)
    # 000044  CHECK_EXC_MATCH
    # 000046  POP_JUMP_FORWARD_IF_FALSE 3 (to 54)
    # 000048  POP_TOP
    # 000050  POP_EXCEPT
    # 000052  JUMP_BACKWARD 24 (to 6)
    # 000054  RERAISE 0
    # 000056  COPY 3
    # 000058  POP_EXCEPT
    # 000060  RERAISE 1
    # 000062  LOAD_CONST 0 (None)
    # 000064  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 86 05 0f 02 8f 0a 1c 05 9b 01 1c 05
def first_above(items, limit):
    try:
        for item in items:
            if item > limit:
                return item
    except KeyError:
        pass
    return None
