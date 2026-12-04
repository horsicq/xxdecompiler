def visit():
    try:
        for value in values:
            use(value)
    except ValueError:
        pass
    after()
    return marker
