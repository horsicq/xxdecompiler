def acquire(first, second):
    with first as a, second as b:
        return combine(a, b)
