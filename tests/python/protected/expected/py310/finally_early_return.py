def choose(flag):
    try:
        return action()
    finally:
        if flag:
            cleanup()
