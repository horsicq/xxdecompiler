# INCOMPLETE Python module; marked fallback bodies are not recovered source
def constant_failure(value):
    assert None, value
def branch_failure(flag, value):
    if flag:
        return 17
    assert None, value
def no_message():
    assert None
def retained_assertion(flag, sink):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # source traversal visits constant slot 4 before slot 3; continuation allocation order is unproven
    ...
    # CPython 3.10, first line 18; 24 code bytes
    # 000000  LOAD_FAST 0 (flag)
    # 000002  POP_JUMP_IF_FALSE 8 (to 16)
    # 000004  LOAD_FAST 1 (sink)
    # 000006  LOAD_CONST 1 (19)
    # 000008  CALL_FUNCTION 1
    # 000010  POP_TOP
    # 000012  LOAD_CONST 4 (29)
    # 000014  RETURN_VALUE
    # 000016  LOAD_ASSERTION_ERROR
    # 000018  LOAD_CONST 3 (unreachable state)
    # 000020  CALL_FUNCTION 1
    # 000022  RAISE_VARARGS 1
