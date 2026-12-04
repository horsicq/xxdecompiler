def f(value):
    match value:
        case Pair(first, second) if first > 0:
            return second
