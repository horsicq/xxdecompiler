def handle(callable):
    try:
        callable()
    except ValueError, TypeError:
        return 2
def assertion(value):
    assert value
    return value
