'try/except inside a with body of a generator.'
def f(lock, rows):
    with lock:
        try:
            (yield rows[0])
        except IndexError:
            (yield None)
