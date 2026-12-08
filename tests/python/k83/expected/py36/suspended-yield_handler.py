'An asynchronous generator yields inside its handler.'
async def f(g):
    try:
        g()
    except ValueError:
        (yield 1)
    return
