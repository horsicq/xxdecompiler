# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_result(items, action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 3; 50 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 20 (to 46)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 9 (to 28)
    # 000010  LOAD_FAST 1 (action)
    # 000012  LOAD_FAST 2 (item)
    # 000014  CALL_FUNCTION 1
    # 000016  STORE_FAST 3 (value)
    # 000018  POP_BLOCK
    # 000020  LOAD_FAST 3 (value)
    # 000022  ROT_TWO
    # 000024  POP_TOP
    # 000026  RETURN_VALUE
    # 000028  DUP_TOP
    # 000030  LOAD_GLOBAL 0 (LookupError)
    # 000032  JUMP_IF_NOT_EXC_MATCH 22 (to 44)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_ABSOLUTE 2 (to 4)
    # 000044  RERAISE 0
    # 000046  LOAD_CONST 0 (None)
    # 000048  RETURN_VALUE
