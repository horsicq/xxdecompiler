# INCOMPLETE Python module; marked fallback bodies are not recovered source
def constant_failure(value):
    assert False, value
def branch_failure(flag, value):
    if flag:
        return 17
    assert False, value
def no_message():
    assert False
def retained_assertion(flag, sink):
    # FALLBACK code object 4; creation site recovered; body unavailable
    # source traversal visits constant slot 3 before slot 2; continuation allocation order is unproven
    ...
    # CPython 3.12, first line 18; 38 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (flag)
    # 000004  POP_JUMP_IF_FALSE 9 (to 24)
    # 000006  PUSH_NULL
    # 000008  LOAD_FAST 1 (sink)
    # 000010  LOAD_CONST 1 (19)
    # 000012  CALL 1
    # 000020  POP_TOP
    # 000022  RETURN_CONST 3 (29)
    # 000024  LOAD_ASSERTION_ERROR
    # 000026  LOAD_CONST 2 (unreachable state)
    # 000028  CALL 0
    # 000036  RAISE_VARARGS 1
