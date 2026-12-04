def accept(action, flag, value):
    try:
        if flag:
            return value
        action()
    except LookupError:
        return None
    else:
        return value
