def visit():
    if enabled:
        try:
            prepare()
        except ValueError:
            pass
        else:
            commit()
    else:
        finish()
    after()
    return marker
