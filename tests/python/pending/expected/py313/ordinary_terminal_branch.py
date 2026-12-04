def visit(manager, value):
    with manager:
        use(value)
    if value:
        finish(value)
        return None
