def visit(values):
    try:
        for value in values:
            if value:
                use(value)
    except ValueError:
        pass
    return values
