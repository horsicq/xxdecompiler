def protected(value):
    try:
        (yield value)
    except ValueError:
        return None
    return None
def expanded(callback, values, options):
    (yield callback(7, *values, **options))
    return None
def keyword_only(callback, options):
    (yield callback(**options))
    return None
def following(value):
    return value * 29
