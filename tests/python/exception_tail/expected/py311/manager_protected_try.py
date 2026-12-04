def accept(action, manager):
    try:
        with manager:
            action(1)
    except OSError:
        action(2)
    return action(3)
