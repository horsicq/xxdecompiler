def f(get):
    match get():
        case 1:
            return 1
        case [a, b] if a and b:
            return a
        case x:
            return x
