# INCOMPLETE Python module; marked fallback bodies are not recovered source
def integer_header(value):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 3; 18 code bytes
    # 000000  NOP
    # 000002  LOAD_FAST 0 (value)
    # 000004  POP_JUMP_IF_FALSE 6 (to 12)
    # 000006  NOP
    # 000008  LOAD_CONST 3 (23)
    # 000010  RETURN_VALUE
    # 000012  LOAD_CONST 2 (17)
    # 000014  STORE_FAST 0 (value)
    # 000016  JUMP_ABSOLUTE 1 (to 2)
def true_header(value):
    # FALLBACK code object 2; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 11; 18 code bytes
    # 000000  NOP
    # 000002  LOAD_FAST 0 (value)
    # 000004  POP_JUMP_IF_FALSE 6 (to 12)
    # 000006  NOP
    # 000008  LOAD_CONST 3 (31)
    # 000010  RETURN_VALUE
    # 000012  LOAD_CONST 2 (29)
    # 000014  STORE_FAST 0 (value)
    # 000016  JUMP_ABSOLUTE 1 (to 2)
