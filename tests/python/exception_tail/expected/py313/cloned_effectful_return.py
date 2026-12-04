def accept(action, flag, value):
    try:
        if flag:
            action(1)
        else:
            action(2)
    except LookupError:
        pass
    return action(value)
