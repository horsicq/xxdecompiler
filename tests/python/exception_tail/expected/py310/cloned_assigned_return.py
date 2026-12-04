def accept(action, flag):
    try:
        if flag is None:
            value = action(1)
        else:
            value = action(2)
    except LookupError:
        return action(3)
    return value
