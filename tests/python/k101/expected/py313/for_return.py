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
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 29; 104 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_LOAD_FAST 1 (table, key)
    # 000006  BINARY_SUBSCR
    # 000010  RETURN_VALUE
    # 000012  PUSH_EXC_INFO
    # 000014  LOAD_GLOBAL 0 (KeyError)
    # 000024  CHECK_EXC_MATCH
    # 000026  POP_JUMP_IF_FALSE 3 (to 36)
    # 000030  POP_TOP
    # 000032  POP_EXCEPT
    # 000034  JUMP_FORWARD 4 (to 44)
    # 000036  RERAISE 0
    # 000038  COPY 3
    # 000040  POP_EXCEPT
    # 000042  RERAISE 1
    # 000044  LOAD_FAST 2 (items)
    # 000046  GET_ITER
    # 000048  FOR_ITER 23 (to 98)
    # 000052  STORE_FAST 3 (item)
    # 000054  LOAD_FAST 3 (item)
    # 000056  LOAD_ATTR 2 (key)
    # 000076  LOAD_FAST 1 (key)
    # 000078  COMPARE_OP 88 (bool(==))
    # 000082  POP_JUMP_IF_TRUE 2 (to 90)
    # 000086  JUMP_BACKWARD 21 (to 48)
    # 000090  LOAD_FAST 3 (item)
    # 000092  SWAP 2
    # 000094  POP_TOP
    # 000096  RETURN_VALUE
    # 000098  END_FOR
    # 000100  POP_TOP
    # 000102  RETURN_CONST 0 (None)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 03 06 00 86 0a 13 03 92 01 13 03
def lookup_inside(table, key, items):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.13, first line 39; 104 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST_LOAD_FAST 1 (table, key)
    # 000006  BINARY_SUBSCR
    # 000010  RETURN_VALUE
    # 000012  PUSH_EXC_INFO
    # 000014  LOAD_GLOBAL 0 (KeyError)
    # 000024  CHECK_EXC_MATCH
    # 000026  POP_JUMP_IF_FALSE 33 (to 96)
    # 000030  POP_TOP
    # 000032  LOAD_FAST 2 (items)
    # 000034  GET_ITER
    # 000036  FOR_ITER 25 (to 90)
    # 000040  STORE_FAST 3 (item)
    # 000042  LOAD_FAST 3 (item)
    # 000044  LOAD_ATTR 2 (key)
    # 000064  LOAD_FAST 1 (key)
    # 000066  COMPARE_OP 88 (bool(==))
    # 000070  POP_JUMP_IF_TRUE 2 (to 78)
    # 000074  JUMP_BACKWARD 21 (to 36)
    # 000078  LOAD_FAST 3 (item)
    # 000080  SWAP 2
    # 000082  POP_TOP
    # 000084  SWAP 2
    # 000086  POP_EXCEPT
    # 000088  RETURN_VALUE
    # 000090  END_FOR
    # 000092  POP_TOP
    # 000094  RAISE_VARARGS 0
    # 000096  RERAISE 0
    # 000098  COPY 3
    # 000100  POP_EXCEPT
    # 000102  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 03 06 00 86 1d 31 03 a7 04 31 03 ad 04 31 03
