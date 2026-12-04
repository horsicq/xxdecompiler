# INCOMPLETE Python module; marked fallback bodies are not recovered source
def visit():
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.10, first line 5; 48 code bytes
    # 000000  LOAD_GLOBAL 0 (enabled)
    # 000002  POP_JUMP_IF_FALSE 19 (to 38)
    # 000004  SETUP_FINALLY 6 (to 18)
    # 000006  LOAD_GLOBAL 1 (prepare)
    # 000008  CALL_FUNCTION 0
    # 000010  POP_TOP
    # 000012  POP_BLOCK
    # 000014  LOAD_GLOBAL 4 (marker)
    # 000016  RETURN_VALUE
    # 000018  DUP_TOP
    # 000020  LOAD_GLOBAL 2 (ValueError)
    # 000022  JUMP_IF_NOT_EXC_MATCH 18 (to 36)
    # 000024  POP_TOP
    # 000026  POP_TOP
    # 000028  POP_TOP
    # 000030  POP_EXCEPT
    # 000032  LOAD_GLOBAL 4 (marker)
    # 000034  RETURN_VALUE
    # 000036  RERAISE 0
    # 000038  LOAD_GLOBAL 3 (finish)
    # 000040  CALL_FUNCTION 0
    # 000042  POP_TOP
    # 000044  LOAD_GLOBAL 4 (marker)
    # 000046  RETURN_VALUE
