# INCOMPLETE Python module; marked fallback bodies are not recovered source
def choose(flag):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # finally cleanup requires P8 pending-exit recovery
    ...
    # CPython 3.10, first line 3; 40 code bytes
    # 000000  SETUP_FINALLY 12 (to 26)
    # 000002  LOAD_GLOBAL 0 (action)
    # 000004  CALL_FUNCTION 0
    # 000006  POP_TOP
    # 000008  POP_BLOCK
    # 000010  LOAD_FAST 0 (flag)
    # 000012  POP_JUMP_IF_FALSE 10 (to 20)
    # 000014  LOAD_GLOBAL 1 (cleanup)
    # 000016  CALL_FUNCTION 0
    # 000018  POP_TOP
    # 000020  LOAD_GLOBAL 2 (result)
    # 000022  CALL_FUNCTION 0
    # 000024  RETURN_VALUE
    # 000026  LOAD_FAST 0 (flag)
    # 000028  POP_JUMP_IF_FALSE 19 (to 38)
    # 000030  LOAD_GLOBAL 1 (cleanup)
    # 000032  CALL_FUNCTION 0
    # 000034  POP_TOP
    # 000036  RERAISE 0
    # 000038  RERAISE 0
