def match_value(value):
    match value:
        case {'key': x, **rest}:
            return x, rest
        case _: return None
