'A coroutine awaits inside the finally suite.'
async def f(lock, job):
    try:
        result = await job.start()
    finally:
        await lock.release()
    return result
