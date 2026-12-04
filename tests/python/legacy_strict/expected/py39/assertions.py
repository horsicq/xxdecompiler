# INCOMPLETE Python module; marked fallback bodies are not recovered source
assert available
def require(value):
    assert value
    return value
def require_message(value, message):
    assert value, message
    return value
def require_pair(left, right):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: conditional value/stack merge
    ...
    # CPython 3.9, first line 16; 16 code bytes
    # 000000  LOAD_FAST 0 (left) | 000002  POP_JUMP_IF_FALSE 8 (to 8) | 000004  LOAD_FAST 1 (right) | 000006  POP_JUMP_IF_TRUE 12 (to 12) | 000008  LOAD_ASSERTION_ERROR | 000010  RAISE_VARARGS 1 | 000012  LOAD_FAST 0 (left) | 000014  RETURN_VALUE | 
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
