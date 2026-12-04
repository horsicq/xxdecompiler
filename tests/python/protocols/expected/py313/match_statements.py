def f(x):
    y = 0
    match x:
        case 1:
            y = 1
            return y
        case [a, b]:
            y = a + b
            return y
        case _: y = 3; return y
