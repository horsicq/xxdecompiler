def required(value):
    assert value
    return value
def message(value, detail):
    assert value, detail
    return None
def explicit(value):
    if not value:
        raise AssertionError
    return None
assert available
assert available, detail
def expanded_error(condition, *messages):
    if not condition:
        raise AssertionError(*messages)
    return None
def pair_error(condition, first, second):
    if not condition:
        raise AssertionError(first, second)
    return None
def indirect_message(condition, render, parts):
    assert condition, render(*parts)
    return None
