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
    # CPython 3.13, first line 18; 48 code bytes
    # 000000  RESUME 0
    # 000002  LOAD_FAST 0 (flag)
    # 000004  TO_BOOL
    # 000012  POP_JUMP_IF_FALSE 9 (to 34)
    # 000016  LOAD_FAST 1 (sink)
    # 000018  PUSH_NULL
    # 000020  LOAD_CONST 1 (19)
    # 000022  CALL 1
    # 000030  POP_TOP
    # 000032  RETURN_CONST 3 (29)
    # 000034  LOAD_ASSERTION_ERROR
    # 000036  LOAD_CONST 2 (unreachable state)
    # 000038  CALL 0
    # 000046  RAISE_VARARGS 1
