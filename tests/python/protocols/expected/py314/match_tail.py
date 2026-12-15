def f(x):
    match x:
        case 1:
            result = 2
            return result * 2
        case [a, b]:
            result = a + b
            return result * 2
        case _:
            result = 3
            return result * 2
