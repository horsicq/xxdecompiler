def choose(flag):
    if flag:
        try:
            action()
        except LookupError:
            pass
        else:
            success()
        following()
    return flag
