def f(read, first):
    try:
        raise first
    finally:
        read()
