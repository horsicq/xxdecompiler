def stages(value):
    try:
        left = read(value)
    except LookupError:
        return value
    try:
        write(left)
    except TypeError:
        return left
    else:
        raise RuntimeError(value)
