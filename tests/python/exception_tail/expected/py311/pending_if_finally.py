def accept(action, flag, value):
    try:
        return value
    finally:
        if flag:
            action(1)
