def f(read, first, second):
    try:
        read()
    except first:
        raise second
    except second:
        raise first
    return None
