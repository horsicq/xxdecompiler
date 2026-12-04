def accept(action, flag, value):
    try:
        action(1)
        return value
    finally:
        if flag:
            action(2)
        else:
            action(3)
