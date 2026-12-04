def parse(value):
    try:
        result = convert(value)
    except (ValueError, TypeError):
        result = 0
    return result
