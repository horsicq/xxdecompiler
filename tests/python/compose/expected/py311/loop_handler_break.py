def visit(values):
    for value in values:
        try:
            use(value)
        except ValueError:
            if stop(value):
                break
            continue
    return values
