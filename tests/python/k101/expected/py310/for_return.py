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
    # CPython 3.10, first line 29; 62 code bytes
    # 000000  SETUP_FINALLY 5 (to 12)
    # 000002  LOAD_FAST 0 (table)
    # 000004  LOAD_FAST 1 (key)
    # 000006  BINARY_SUBSCR
    # 000008  POP_BLOCK
    # 000010  RETURN_VALUE
    # 000012  DUP_TOP
    # 000014  LOAD_GLOBAL 0 (KeyError)
    # 000016  JUMP_IF_NOT_EXC_MATCH 14 (to 28)
    # 000018  POP_TOP
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_EXCEPT
    # 000026  JUMP_FORWARD 1 (to 30)
    # 000028  RERAISE 0
    # 000030  LOAD_FAST 2 (items)
    # 000032  GET_ITER
    # 000034  FOR_ITER 11 (to 58)
    # 000036  STORE_FAST 3 (item)
    # 000038  LOAD_FAST 3 (item)
    # 000040  LOAD_ATTR 1 (key)
    # 000042  LOAD_FAST 1 (key)
    # 000044  COMPARE_OP 2 (==)
    # 000046  POP_JUMP_IF_FALSE 28 (to 56)
    # 000048  LOAD_FAST 3 (item)
    # 000050  ROT_TWO
    # 000052  POP_TOP
    # 000054  RETURN_VALUE
    # 000056  JUMP_ABSOLUTE 17 (to 34)
    # 000058  LOAD_CONST 0 (None)
    # 000060  RETURN_VALUE
def lookup_inside(table, key, items):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.10, first line 39; 60 code bytes
    # 000000  SETUP_FINALLY 5 (to 12)
    # 000002  LOAD_FAST 0 (table)
    # 000004  LOAD_FAST 1 (key)
    # 000006  BINARY_SUBSCR
    # 000008  POP_BLOCK
    # 000010  RETURN_VALUE
    # 000012  DUP_TOP
    # 000014  LOAD_GLOBAL 0 (KeyError)
    # 000016  JUMP_IF_NOT_EXC_MATCH 29 (to 58)
    # 000018  POP_TOP
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  LOAD_FAST 2 (items)
    # 000026  GET_ITER
    # 000028  FOR_ITER 13 (to 56)
    # 000030  STORE_FAST 3 (item)
    # 000032  LOAD_FAST 3 (item)
    # 000034  LOAD_ATTR 1 (key)
    # 000036  LOAD_FAST 1 (key)
    # 000038  COMPARE_OP 2 (==)
    # 000040  POP_JUMP_IF_FALSE 27 (to 54)
    # 000042  LOAD_FAST 3 (item)
    # 000044  ROT_TWO
    # 000046  POP_TOP
    # 000048  ROT_FOUR
    # 000050  POP_EXCEPT
    # 000052  RETURN_VALUE
    # 000054  JUMP_ABSOLUTE 14 (to 28)
    # 000056  RAISE_VARARGS 0
    # 000058  RERAISE 0
