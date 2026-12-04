# INCOMPLETE Python module; marked fallback bodies are not recovered source
def accept(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 3; 46 code bytes
    # 000000  NOP
    # 000002  SETUP_FINALLY 7 (to 18)
    # 000004  LOAD_FAST 0 (action)
    # 000006  LOAD_CONST 2 (1)
    # 000008  CALL_FUNCTION 1
    # 000010  POP_TOP
    # 000012  POP_BLOCK
    # 000014  LOAD_CONST 0 (None)
    # 000016  RETURN_VALUE
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 0 (LookupError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 21 (to 42)
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  LOAD_FAST 0 (action)
    # 000032  LOAD_CONST 3 (2)
    # 000034  CALL_FUNCTION 1
    # 000036  POP_TOP
    # 000038  POP_EXCEPT
    # 000040  JUMP_FORWARD 1 (to 44)
    # 000042  RERAISE 0
    # 000044  JUMP_ABSOLUTE 1 (to 2)
