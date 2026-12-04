def visit(value):
    if value:
        try:
            use(value)
        except ValueError as error:
            report(error)
    else:
        finish()
    return value
