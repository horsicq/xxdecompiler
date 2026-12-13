# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K101 fixture: a return from an unprotected for loop in a function that has a try statement elsewhere.'
import os
def find_user(names):
    for name in names:
        user = os.environ.get(name)
        if not user:
            continue
        return user
    try:
        return os.getlogin()
    except OSError:
        return None
def first_match(candidates, test, fallback):
    for item in candidates:
        if not test(item):
            continue
        return item
    try:
        value = fallback()
    except LookupError:
        value = None
    return value
def lookup_after(table, key, items):
    try:
        return table[key]
    except KeyError:
        pass
    for item in items:
        if not item.key == key:
            continue
        return item
def lookup_inside(table, key, items):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.14, first line 39; 116 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_BORROW_LOAD_FAST_BORROW 1 (table, key)
    # 000006  BINARY_OP 26 ([])
    # 000018  RETURN_VALUE
    # 000020  PUSH_EXC_INFO
    # 000022  LOAD_GLOBAL 0 (KeyError)
    # 000032  CHECK_EXC_MATCH
    # 000034  POP_JUMP_IF_FALSE 35 (to 108)
    # 000038  NOT_TAKEN
    # 000040  POP_TOP
    # 000042  LOAD_FAST 2 (items)
    # 000044  GET_ITER
    # 000046  FOR_ITER 26 (to 102)
    # 000050  STORE_FAST 3 (item)
    # 000052  LOAD_FAST 3 (item)
    # 000054  LOAD_ATTR 2 (key)
    # 000074  LOAD_FAST 1 (key)
    # 000076  COMPARE_OP 88 (bool(==))
    # 000080  POP_JUMP_IF_TRUE 3 (to 90)
    # 000084  NOT_TAKEN
    # 000086  JUMP_BACKWARD 22 (to 46)
    # 000090  LOAD_FAST 3 (item)
    # 000092  SWAP 2
    # 000094  POP_TOP
    # 000096  SWAP 2
    # 000098  POP_EXCEPT
    # 000100  RETURN_VALUE
    # 000102  END_FOR
    # 000104  POP_ITER
    # 000106  RAISE_VARARGS 0
    # 000108  RERAISE 0
    # 000110  COPY 3
    # 000112  POP_EXCEPT
    # 000114  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 07 0a 00 8a 1e 37 03 ad 04 37 03 b3 04 37 03
