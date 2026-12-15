def f(x):
    match x:
        case [C(a), {'b': [b, *tail]}]:
            return a, b, tail
        case _:
            return None
