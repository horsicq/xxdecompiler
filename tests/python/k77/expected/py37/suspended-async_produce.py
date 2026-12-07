'An asynchronous generator yields and awaits below try/finally.'
async def f(lock, rows):
    try:
        (yield rows)
        await lock.wait()
    finally:
        lock.release()
