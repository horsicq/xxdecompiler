def parse(value):
    try:
        result = convert(value)
    except ValueError:
        result = fallback(value)
    else:
        result = finish(result)
    return result
