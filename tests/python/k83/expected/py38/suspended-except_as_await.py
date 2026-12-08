'A coroutine awaits inside a try body whose handler binds the exception.'
async def f(rows, g):
    try:
        await rows
    except KeyError as e:
        g(e)
    return None
