# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose_route(parcel):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # reachable instruction has no source or machinery claim
    ...
    # CPython 3.10, first line 3; 38 code bytes
    # 000000  SETUP_FINALLY 7 (to 16)
    # 000002  LOAD_FAST 0 (parcel)
    # 000004  LOAD_ATTR 0 (action)
    # 000006  STORE_FAST 1 (action)
    # 000008  POP_BLOCK
    # 000010  LOAD_FAST 1 (action)
    # 000012  CALL_FUNCTION 0
    # 000014  RETURN_VALUE
    # 000016  DUP_TOP
    # 000018  LOAD_GLOBAL 1 (AttributeError)
    # 000020  JUMP_IF_NOT_EXC_MATCH 18 (to 36)
    # 000022  POP_TOP
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_EXCEPT
    # 000030  LOAD_FAST 0 (parcel)
    # 000032  LOAD_ATTR 2 (default)
    # 000034  RETURN_VALUE
    # 000036  RERAISE 0
