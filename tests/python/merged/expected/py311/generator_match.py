def choose(value):
    match value:
        case [a, b]:
            (yield a)
            return None
        case _:
            (yield value)
            return None
