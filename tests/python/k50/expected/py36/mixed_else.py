def f(work, flag):
    try:
        work()
    except ValueError:
        work(1)
    except:
        work(2)
    else:
        work(3)
    return flag
