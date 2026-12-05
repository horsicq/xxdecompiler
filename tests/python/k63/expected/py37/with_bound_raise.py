def f(opener, key, report):
    with opener(key) as stream:
        report(stream)
        raise ValueError(key)
    return key
