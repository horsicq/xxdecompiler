def f(x):
    match x:
        case (C(a, b, key=c) as whole) if c:
            return whole
        case ns.V:
            return 1
        case _: return 0
