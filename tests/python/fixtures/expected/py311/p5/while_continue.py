def scan(n):
    while n > 0:
        n -= 1
        if n == 2:
            continue
        visit(n)
    return n
