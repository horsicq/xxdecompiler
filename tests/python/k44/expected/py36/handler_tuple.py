def f(read, first):
    try:
        read()
    except first:
        return 11, 22, 33
    return None
