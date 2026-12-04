def visit():
    while enabled:
        try:
            if skip():
                continue
            prepare()
        except ValueError:
            break
    after()
    return marker
