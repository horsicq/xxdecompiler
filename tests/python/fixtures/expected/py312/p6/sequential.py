def stages(value):
    try:
        left = read(value)
    except LookupError:
        return value
    try:
        write(left)
    except TypeError:
        return left
    raise RuntimeError(value)
