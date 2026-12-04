def visit():
    if enabled:
        try:
            prepare()
        except ValueError:
            pass
        return None
    finish()
    return None
