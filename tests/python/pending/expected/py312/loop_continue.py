def visit(manager, values):
    for value in values:
        with manager:
            if value:
                continue
            use(value)
