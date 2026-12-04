def f(work, flag):
    try:
        work()
    except ValueError:
        if flag:
            return work(flag)
        else:
            return flag
    return None
