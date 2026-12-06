# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_success(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 3; 52 code bytes
    # 000000  LOAD_CONST 0 (None)
    # 000002  STORE_FAST 2 (result)
    # 000004  LOAD_FAST 0 (items)
    # 000006  GET_ITER
    # 000008  FOR_ITER 19 (to 48)
    # 000010  STORE_FAST 3 (item)
    # 000012  SETUP_FINALLY 8 (to 30)
    # 000014  LOAD_FAST 1 (action)
    # 000016  LOAD_FAST 3 (item)
    # 000018  CALL_FUNCTION 1
    # 000020  STORE_FAST 2 (result)
    # 000022  POP_BLOCK
    # 000024  POP_TOP
    # 000026  LOAD_FAST 2 (result)
    # 000028  RETURN_VALUE
    # 000030  DUP_TOP
    # 000032  LOAD_GLOBAL 0 (LookupError)
    # 000034  JUMP_IF_NOT_EXC_MATCH 23 (to 46)
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_EXCEPT
    # 000044  JUMP_ABSOLUTE 4 (to 8)
    # 000046  RERAISE 0
    # 000048  LOAD_FAST 2 (result)
    # 000050  RETURN_VALUE
