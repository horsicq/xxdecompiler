def f(read, first):
    try:
        read()
    except first:
        return False
    return True
