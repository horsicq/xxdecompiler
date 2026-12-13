# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K101 fixture: a return from an unprotected for loop in a function that has a try statement elsewhere.'
import os
def find_user(names):
    for name in names:
        user = os.environ.get(name)
        if user:
            return user
    try:
        return os.getlogin()
    except OSError:
        return None
def first_match(candidates, test, fallback):
    for item in candidates:
        if test(item):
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
    # CPython 3.11, first line 29; 96 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_FAST 1 (key)
    # 000008  BINARY_SUBSCR
    # 000018  RETURN_VALUE
    # 000020  PUSH_EXC_INFO
    # 000022  LOAD_GLOBAL 0 (KeyError)
    # 000034  CHECK_EXC_MATCH
    # 000036  POP_JUMP_FORWARD_IF_FALSE 3 (to 44)
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_FORWARD 4 (to 52)
    # 000044  RERAISE 0
    # 000046  COPY 3
    # 000048  POP_EXCEPT
    # 000050  RERAISE 1
    # 000052  LOAD_FAST 2 (items)
    # 000054  GET_ITER
    # 000056  FOR_ITER 17 (to 92)
    # 000058  STORE_FAST 3 (item)
    # 000060  LOAD_FAST 3 (item)
    # 000062  LOAD_ATTR 1 (key)
    # 000072  LOAD_FAST 1 (key)
    # 000074  COMPARE_OP 2 (==)
    # 000080  POP_JUMP_FORWARD_IF_FALSE 4 (to 90)
    # 000082  LOAD_FAST 3 (item)
    # 000084  SWAP 2
    # 000086  POP_TOP
    # 000088  RETURN_VALUE
    # 000090  JUMP_BACKWARD 18 (to 56)
    # 000092  LOAD_CONST 0 (None)
    # 000094  RETURN_VALUE
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 07 0a 00 8a 0a 17 03 96 01 17 03
def lookup_inside(table, key, items):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.11, first line 39; 94 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_FAST 1 (key)
    # 000008  BINARY_SUBSCR
    # 000018  RETURN_VALUE
    # 000020  PUSH_EXC_INFO
    # 000022  LOAD_GLOBAL 0 (KeyError)
    # 000034  CHECK_EXC_MATCH
    # 000036  POP_JUMP_FORWARD_IF_FALSE 24 (to 86)
    # 000038  POP_TOP
    # 000040  LOAD_FAST 2 (items)
    # 000042  GET_ITER
    # 000044  FOR_ITER 19 (to 84)
    # 000046  STORE_FAST 3 (item)
    # 000048  LOAD_FAST 3 (item)
    # 000050  LOAD_ATTR 1 (key)
    # 000060  LOAD_FAST 1 (key)
    # 000062  COMPARE_OP 2 (==)
    # 000068  POP_JUMP_FORWARD_IF_FALSE 6 (to 82)
    # 000070  LOAD_FAST 3 (item)
    # 000072  SWAP 2
    # 000074  POP_TOP
    # 000076  SWAP 2
    # 000078  POP_EXCEPT
    # 000080  RETURN_VALUE
    # 000082  JUMP_BACKWARD 20 (to 44)
    # 000084  RAISE_VARARGS 0
    # 000086  RERAISE 0
    # 000088  COPY 3
    # 000090  POP_EXCEPT
    # 000092  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 07 0a 00 8a 1d 2c 03 a9 03 2c 03
