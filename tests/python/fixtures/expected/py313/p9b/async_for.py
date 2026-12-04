async def f(xs):
    async for x in xs:
        use(x)
    done()
    return 7
