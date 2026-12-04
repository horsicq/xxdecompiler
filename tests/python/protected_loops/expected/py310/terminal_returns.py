# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_result(items):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 4; 46 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 18 (to 42)
    # 000006  STORE_FAST 1 (item)
    # 000008  SETUP_FINALLY 7 (to 24)
    # 000010  LOAD_FAST 1 (item)
    # 000012  LOAD_METHOD 0 (fetch)
    # 000014  CALL_METHOD 0
    # 000016  POP_BLOCK
    # 000018  ROT_TWO
    # 000020  POP_TOP
    # 000022  RETURN_VALUE
    # 000024  DUP_TOP
    # 000026  LOAD_GLOBAL 1 (KeyError)
    # 000028  JUMP_IF_NOT_EXC_MATCH 20 (to 40)
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  POP_TOP
    # 000036  POP_EXCEPT
    # 000038  JUMP_ABSOLUTE 2 (to 4)
    # 000040  RERAISE 0
    # 000042  LOAD_CONST 0 (None)
    # 000044  RETURN_VALUE
def first_call(items, fetch):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 13; 50 code bytes
    # 000000  LOAD_FAST 0 (items)
    # 000002  GET_ITER
    # 000004  FOR_ITER 20 (to 46)
    # 000006  STORE_FAST 2 (item)
    # 000008  SETUP_FINALLY 7 (to 24)
    # 000010  LOAD_FAST 1 (fetch)
    # 000012  LOAD_FAST 2 (item)
    # 000014  CALL_FUNCTION 1
    # 000016  POP_BLOCK
    # 000018  ROT_TWO
    # 000020  POP_TOP
    # 000022  RETURN_VALUE
    # 000024  DUP_TOP
    # 000026  LOAD_GLOBAL 0 (KeyError)
    # 000028  LOAD_GLOBAL 1 (ValueError)
    # 000030  BUILD_TUPLE 2
    # 000032  JUMP_IF_NOT_EXC_MATCH 22 (to 44)
    # 000034  POP_TOP
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_EXCEPT
    # 000042  JUMP_ABSOLUTE 2 (to 4)
    # 000044  RERAISE 0
    # 000046  LOAD_CONST 0 (None)
    # 000048  RETURN_VALUE
