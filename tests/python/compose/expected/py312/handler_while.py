def visit(value):
    try:
        use(value)
    except ValueError:
        while value:
            value = step(value)
    return value
