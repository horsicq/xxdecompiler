def visit(value):
    if value:
        try:
            use(value)
        except ValueError as error:
            report(error)
        return value
    finish()
    return value
