def visit(manager, values):
    for value in values:
        with manager:
            if value:
                return None
            use(value)
