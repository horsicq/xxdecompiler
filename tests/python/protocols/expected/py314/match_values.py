def f(x):
    match x:
        case ns.First:
            return 1
        case ns.Second:
            return 2
        case _: return 0
