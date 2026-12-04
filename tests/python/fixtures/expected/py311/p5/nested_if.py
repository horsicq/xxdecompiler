def scan(a, b, c):
    if a:
        if b:
            consume(c)
        else:
            other(c)
    else:
        empty()
    return c
