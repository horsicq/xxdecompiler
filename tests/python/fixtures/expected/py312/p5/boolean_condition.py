def choose(a, b, c):
    if a:
        if b or c:
            consume(a)
    return b
