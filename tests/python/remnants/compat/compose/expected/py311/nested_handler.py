def visit(value):
    try:
        use(value)
    except ValueError:
        if value:
            try:
                repair(value)
            except KeyError:
                pass
    return value
