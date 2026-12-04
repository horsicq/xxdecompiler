def choose(value):
    try:
        match value:
            case [a, b]:
                (yield a)
            case _: (yield value)
        audit(value)
    except ValueError:
        (yield None)
    return None
