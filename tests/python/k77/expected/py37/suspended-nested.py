'try/finally inside a with body, both crossed by suspensions.'
def f(lock, other, rows):
    with lock:
        try:
            (yield rows)
        finally:
            other.release()
        (yield other)
