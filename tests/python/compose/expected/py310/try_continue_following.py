def visit(values):
    for value in values:
        try:
            record(value)
            continue
        except ValueError:
            pass
        recover(value)
    return values
