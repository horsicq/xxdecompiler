def f(x):
    match x:
        case {'x': a, 'y': [b, *tail], **rest}:
            return rest
        case {'z': a}:
            return a
        case _: return 0
