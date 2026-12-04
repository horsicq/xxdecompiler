def choose(flag):
    try:
        if flag:
            return left()
        return right()
    except TypeError:
        return None
