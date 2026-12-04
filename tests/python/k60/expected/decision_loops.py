def mixed(a, b, c):
    while a and (b or c):
        a = step(a)
    return a
def disjunction(a, b, c):
    while a and b or c:
        c = step(c)
    return c
def continued(a, b, c):
    while a and (b or c):
        if skip(a):
            a = step(a)
            continue
        consume(a)
        a = step(a)
    return a
def broken(a, b, c):
    while a and (b or c):
        if done(a):
            pass
            return a
        a = step(a)
    consume(c)
    return a
