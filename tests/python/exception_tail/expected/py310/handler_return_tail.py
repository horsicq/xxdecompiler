def accept(action, flag, value):
    try:
        action(1)
    except LookupError:
        if flag:
            return None
        action(2)
    return value
