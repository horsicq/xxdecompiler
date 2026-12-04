def match_value(value):
    match value:
        case [first, *rest]:
            return first, rest
        case _: return None
