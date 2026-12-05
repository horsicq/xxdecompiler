def f(flag, key, report):
    if flag:
        report(key)
        raise ValueError(key)
    else:
        report(flag)
    report(11)
    return key
