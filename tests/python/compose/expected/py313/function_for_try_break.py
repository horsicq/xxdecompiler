def visit():
    for value in values:
        try:
            if stop(value):
                break
            use(value)
        except ValueError:
            continue
    after()
    return marker
