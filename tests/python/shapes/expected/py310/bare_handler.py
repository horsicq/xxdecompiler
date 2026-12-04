# INCOMPLETE Python module; marked fallback bodies are not recovered source
def bare_handler(action):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.10, first line 3; 26 code bytes
    # 000000  SETUP_FINALLY 6 (to 14)
    # 000002  LOAD_FAST 0 (action)
    # 000004  CALL_FUNCTION 0
    # 000006  POP_TOP
    # 000008  POP_BLOCK
    # 000010  LOAD_CONST 1 (17)
    # 000012  RETURN_VALUE
    # 000014  POP_TOP
    # 000016  POP_TOP
    # 000018  POP_TOP
    # 000020  POP_EXCEPT
    # 000022  LOAD_CONST 2 (23)
    # 000024  RETURN_VALUE
