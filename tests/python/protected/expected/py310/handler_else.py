def choose():
    try:
        action()
    except LookupError:
        pass
    else:
        success()
    following()
    return None
