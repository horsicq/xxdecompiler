def choose(flag, consume):
    if flag:
        consume((True, 1, False, 0, 0.0))
    else:
        consume((b'bytes', 'text', 'a\x00b'))
    return None
def repeated(flag, consume):
    if flag:
        consume((5, 5, 7))
    else:
        consume((7, 5))
    return None
def keywords(flag, consume):
    if flag:
        consume(alpha=11, beta=13)
    else:
        consume(gamma=17)
    return None
