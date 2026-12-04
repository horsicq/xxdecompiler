def accept(action, flag, value):
    try:
        if flag:
            action(1)
    except LookupError:
        pass
    return value
