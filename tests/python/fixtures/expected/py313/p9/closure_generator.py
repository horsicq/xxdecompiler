def outer(x):
    def values():
        (yield x)
        return None
    return values
