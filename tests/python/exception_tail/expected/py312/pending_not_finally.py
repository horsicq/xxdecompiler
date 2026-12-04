def accept(action, flag, value):
    try:
        return value
    finally:
        if not flag:
            action(1)
        else:
            action(2)
