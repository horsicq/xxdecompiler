def accept(action, flag):
    try:
        return action(1)
    finally:
        if flag:
            action(2)
        else:
            action(3)
