def visit():
    if enabled:
        try:
            prepare()
        except ValueError:
            pass
    else:
        finish()
    return marker
