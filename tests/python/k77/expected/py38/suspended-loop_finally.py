'try/finally in a loop body of a generator.'
def f(rows, lock):
    for row in rows:
        try:
            (yield row)
        finally:
            lock.release()
