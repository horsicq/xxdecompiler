def outer():
    captured = 1
    def directive_only():
        nonlocal captured
        pass
    def mixed(value):
        nonlocal captured
        return value + 1
    def middle():
        def inner():
            nonlocal captured
            pass
        return inner
    return directive_only, mixed, middle
