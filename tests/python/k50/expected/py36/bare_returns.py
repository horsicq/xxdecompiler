def f(work, flag):
    try:
        return work()
    except:
        return flag
