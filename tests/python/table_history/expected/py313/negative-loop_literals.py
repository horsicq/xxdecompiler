# INCOMPLETE Python module; marked fallback bodies are not recovered source
def integer_header(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal visits constant slot 2 before slot 1; continuation allocation order is unproven
    ...
    # CPython 3.13, first line 3; 30 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (value)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 2 (to 22)
    # 000018  NOP
    # 000020  RETURN_CONST 2 (23)
    # 000022  LOAD_CONST 1 (17)
    # 000024  STORE_FAST 0 (value)
    # 000026  JUMP_BACKWARD 13 (to 4)
def true_header(value):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 2 before slot 1; continuation allocation order is unproven
    ...
    # CPython 3.13, first line 11; 30 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (value)
    # 000006  TO_BOOL
    # 000014  POP_JUMP_IF_FALSE 2 (to 22)
    # 000018  NOP
    # 000020  RETURN_CONST 2 (31)
    # 000022  LOAD_CONST 1 (29)
    # 000024  STORE_FAST 0 (value)
    # 000026  JUMP_BACKWARD 13 (to 4)
