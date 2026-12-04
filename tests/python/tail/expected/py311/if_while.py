def f(permitted, current):
    if permitted:
        while current:
            current = advance(current)
    return current
