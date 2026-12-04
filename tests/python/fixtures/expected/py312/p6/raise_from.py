def parse(value):
    try:
        return convert(value)
    except ValueError as error:
        raise RuntimeError(value) from error
