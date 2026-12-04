def scan(a, b, c):
    if a:
        if b:
            consume(c)
            return c
        other(c)
        return c
    empty()
    return c
