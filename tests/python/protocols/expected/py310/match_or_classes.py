def f(x):
    match x:
        case (C(a) | D(a)):
            return a
        case _:
            return 0
