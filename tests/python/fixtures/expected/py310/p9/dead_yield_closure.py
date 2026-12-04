def outer(x):
    def values():
        if False:
            (yield (x,))
    return values
