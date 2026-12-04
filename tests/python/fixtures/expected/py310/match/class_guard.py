def match_value(value):
    match value:
        case Point(x, y) if x > 0:
            return y
