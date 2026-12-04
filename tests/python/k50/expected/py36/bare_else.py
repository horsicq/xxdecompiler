def f(work, flag):
    try:
        work()
    except:
        work(1)
    else:
        work(2)
    return flag
