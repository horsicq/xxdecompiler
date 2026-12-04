assert available
def require(value):
    assert value
    return value
def require_message(value, message):
    assert value, message
    return value
def require_pair(left, right):
    assert left and right
    return left
def require_never():
    assert False, 'unavailable'
    return None
def explicit_keyword(condition, detail):
    if not condition:
        raise AssertionError(detail=detail)
    return None
def assertion_then_loop(condition, items):
    assert condition
    for item in items:
        consume(item)
    return None
def assertion_in_loop(items):
    for item in items:
        assert item
        consume(item)
    return None
