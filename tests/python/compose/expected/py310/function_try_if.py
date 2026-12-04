def visit():
    try:
        if enabled:
            prepare()
        else:
            recover()
    except ValueError:
        pass
    after()
    return marker
