def parse_parts(text, first, second):
    try:
        left, right = first(text)
    except ValueError:
        raise ValueError('bad input') from None
    if right:
        try:
            tail = second(right)
        except ValueError:
            raise ValueError('bad tail') from None
        else:
            return left + tail
    tail = [0, None]
    return left + tail
