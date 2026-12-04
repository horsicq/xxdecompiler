def accept(action):
    pass
    pass
    try:
        action()
    except LookupError:
        action(None)
    return None
