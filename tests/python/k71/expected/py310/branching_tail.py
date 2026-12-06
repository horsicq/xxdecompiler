# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose_branch(parcel, alternate):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # effectful continuation after restoring exception state is not factored
    ...
    # CPython 3.10, first line 3; 54 code bytes
    # 000000  SETUP_FINALLY 5 (to 12)
    # 000002  LOAD_FAST 0 (parcel)
    # 000004  LOAD_ATTR 0 (action)
    # 000006  STORE_FAST 2 (action)
    # 000008  POP_BLOCK
    # 000010  JUMP_FORWARD 11 (to 34)
    # 000012  DUP_TOP
    # 000014  LOAD_GLOBAL 1 (AttributeError)
    # 000016  JUMP_IF_NOT_EXC_MATCH 16 (to 32)
    # 000018  POP_TOP
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_EXCEPT
    # 000026  LOAD_FAST 0 (parcel)
    # 000028  LOAD_ATTR 2 (default)
    # 000030  RETURN_VALUE
    # 000032  RERAISE 0
    # 000034  LOAD_FAST 1 (alternate)
    # 000036  POP_JUMP_IF_FALSE 23 (to 46)
    # 000038  LOAD_FAST 2 (action)
    # 000040  LOAD_FAST 1 (alternate)
    # 000042  CALL_FUNCTION 1
    # 000044  RETURN_VALUE
    # 000046  LOAD_FAST 2 (action)
    # 000048  LOAD_FAST 0 (parcel)
    # 000050  CALL_FUNCTION 1
    # 000052  RETURN_VALUE
