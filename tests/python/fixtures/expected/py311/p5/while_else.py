def scan(n):
    while n > 0:
        n -= 1
        if stop(n):
            break
    else:
        empty()
    return n
