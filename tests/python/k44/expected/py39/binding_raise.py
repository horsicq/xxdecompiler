def f(read, first, second):
    try:
        read()
    except first as error:
        raise second
    return None
