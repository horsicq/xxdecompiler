def visit(value):
    if invalid(value):
        raise ValueError(value)
    pass
    try:
        return read(value)
    except KeyError:
        raise
    except ValueError as error:
        if accepted(error):
            return None
        raise
