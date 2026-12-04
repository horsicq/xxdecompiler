# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 3; 30 code bytes
    # 000000  NOP
    # 000002  SETUP_FINALLY 4 (to 12)
    # 000004  LOAD_FAST 0 (action)
    # 000006  CALL_FUNCTION 0
    # 000008  POP_BLOCK
    # 000010  RETURN_VALUE
    # 000012  DUP_TOP
    # 000014  LOAD_GLOBAL 0 (LookupError)
    # 000016  JUMP_IF_NOT_EXC_MATCH 14 (to 28)
    # 000018  POP_TOP
    # 000020  POP_TOP
    # 000022  POP_TOP
    # 000024  POP_EXCEPT
    # 000026  JUMP_ABSOLUTE 0 (to 0)
    # 000028  RERAISE 0
