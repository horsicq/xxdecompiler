def f(work, flag):
    try:
        return work()
    except ValueError:
        return flag
    except:
        return work(flag)
