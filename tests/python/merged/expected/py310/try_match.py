def choose(value):
    try:
        match value:
            case [a, b]:
                result = a
            case _: result = value
        audit(result)
    except ValueError:
        result = None
    return result
