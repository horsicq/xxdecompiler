def f(work, flag):
    try:
        return work()
    except ValueError:
        if flag:
            return 1
        else:
            return 2
