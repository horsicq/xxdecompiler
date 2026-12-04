def constant_failure(value):
    assert None, value
def branch_failure(flag, value):
    if flag:
        return 17
    assert None, value
def no_message():
    assert None
def retained_assertion(flag, sink):
    if flag:
        sink(19)
    else:
        assert 0 if 0 else None, 'unreachable state'
    return 29
