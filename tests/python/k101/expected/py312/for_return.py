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
    # CPython 3.12, first line 29; 98 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_FAST 1 (key)
    # 000008  BINARY_SUBSCR
    # 000012  RETURN_VALUE
    # 000014  PUSH_EXC_INFO
    # 000016  LOAD_GLOBAL 0 (KeyError)
    # 000026  CHECK_EXC_MATCH
    # 000028  POP_JUMP_IF_FALSE 3 (to 36)
    # 000030  POP_TOP
    # 000032  POP_EXCEPT
    # 000034  JUMP_FORWARD 4 (to 44)
    # 000036  RERAISE 0
    # 000038  COPY 3
    # 000040  POP_EXCEPT
    # 000042  RERAISE 1
    # 000044  LOAD_FAST 2 (items)
    # 000046  GET_ITER
    # 000048  FOR_ITER 21 (to 94)
    # 000052  STORE_FAST 3 (item)
    # 000054  LOAD_FAST 3 (item)
    # 000056  LOAD_ATTR 2 (key)
    # 000076  LOAD_FAST 1 (key)
    # 000078  COMPARE_OP 40 (==)
    # 000082  POP_JUMP_IF_TRUE 1 (to 86)
    # 000084  JUMP_BACKWARD 19 (to 48)
    # 000086  LOAD_FAST 3 (item)
    # 000088  SWAP 2
    # 000090  POP_TOP
    # 000092  RETURN_VALUE
    # 000094  END_FOR
    # 000096  RETURN_CONST 0 (None)
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 04 07 00 87 09 13 03 92 01 13 03
def lookup_inside(table, key, items):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.12, first line 39; 98 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_FAST 1 (key)
    # 000008  BINARY_SUBSCR
    # 000012  RETURN_VALUE
    # 000014  PUSH_EXC_INFO
    # 000016  LOAD_GLOBAL 0 (KeyError)
    # 000026  CHECK_EXC_MATCH
    # 000028  POP_JUMP_IF_FALSE 30 (to 90)
    # 000030  POP_TOP
    # 000032  LOAD_FAST 2 (items)
    # 000034  GET_ITER
    # 000036  FOR_ITER 23 (to 86)
    # 000040  STORE_FAST 3 (item)
    # 000042  LOAD_FAST 3 (item)
    # 000044  LOAD_ATTR 2 (key)
    # 000064  LOAD_FAST 1 (key)
    # 000066  COMPARE_OP 40 (==)
    # 000070  POP_JUMP_IF_TRUE 1 (to 74)
    # 000072  JUMP_BACKWARD 19 (to 36)
    # 000074  LOAD_FAST 3 (item)
    # 000076  SWAP 2
    # 000078  POP_TOP
    # 000080  SWAP 2
    # 000082  POP_EXCEPT
    # 000084  RETURN_VALUE
    # 000086  END_FOR
    # 000088  RAISE_VARARGS 0
    # 000090  RERAISE 0
    # 000092  COPY 3
    # 000094  POP_EXCEPT
    # 000096  RERAISE 1
    # exception table: 16 encoded bytes (validated)
    # exception bytes +0: 82 04 07 00 87 1d 2e 03 a5 04 2e 03 ab 03 2e 03
