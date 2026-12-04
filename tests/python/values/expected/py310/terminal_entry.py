def after_return(stop, consume, a, b, c):
    if stop:
        return 17
    else:
        result = a if c else b
        return consume(result)
def after_raise(stop, consume, a, b, c):
    if stop:
        raise ValueError('stopped')
    result = a if c else b
    return consume(result)
def after_nested_exit(stop, other, consume, a, b, c):
    if stop:
        if other:
            return 29
        raise ValueError('other')
    consume(a if c else b)
    return a
def after_none(stop, consume, a, b, c):
    if stop:
        return None
    else:
        result = a if c else b
        consume(result)
        return None
