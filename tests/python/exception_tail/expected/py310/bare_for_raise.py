# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # unreachable instructions require metadata/dead-code recovery
    ...
    # CPython 3.10, first line 3; 42 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 16 (to 38)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 6 (to 22)
    # 000010  LOAD_FAST 1 (action)
    # 000012  LOAD_FAST 2 (item)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_TOP
    # 000018  POP_BLOCK
    # 000020  JUMP_ABSOLUTE 2 (to 4)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  LOAD_FAST 1 (action)
    # 000030  LOAD_CONST 0 (None)
    # 000032  CALL_FUNCTION 1
    # 000034  POP_TOP
    # 000036  RAISE_VARARGS 0
    # 000038  LOAD_CONST 0 (None)
    # 000040  RETURN_VALUE
