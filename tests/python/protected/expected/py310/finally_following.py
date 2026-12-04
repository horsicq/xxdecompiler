def choose(flag):
    try:
        action()
    finally:
        if flag:
            cleanup()
    following()
