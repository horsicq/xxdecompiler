def visit(manager, values):
    for value in values:
        with manager:
            if value:
                break
            use(value)
    else:
        return values
    return values
