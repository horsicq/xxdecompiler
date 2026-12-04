def visit(value):
    try:
        while value:
            if stop(value):
                break
            value = step(value)
    except ValueError:
        recover()
    return value
