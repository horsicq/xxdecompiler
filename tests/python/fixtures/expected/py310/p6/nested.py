def parse(value):
    try:
        try:
            result = convert(value)
        except TypeError:
            result = 0
    except ValueError:
        result = 1
    return result
