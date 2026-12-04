def visit():
    while enabled:
        try:
            prepare()
        except ValueError:
            pass
    after()
    return marker
