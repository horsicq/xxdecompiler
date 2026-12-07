'A generator suspends inside the body of try/finally.'
def f(lock, rows):
    lock.acquire()
    try:
        (yield rows)
        (yield len(rows))
    finally:
        lock.release()
