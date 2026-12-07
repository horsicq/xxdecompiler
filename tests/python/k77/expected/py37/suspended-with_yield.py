'A generator suspends inside a with body.'
def f(lock, rows):
    with lock:
        (yield rows)
        (yield len(rows))
