'A coroutine awaits inside the body of try/finally.'
async def f(lock, job):
    try:
        await job.start()
    finally:
        lock.release()
    return job
