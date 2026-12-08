'A coroutine awaits inside try with a handler and an else suite.'
async def f(self):
    try:
        await self.athrow()
    except GeneratorExit:
        pass
    else:
        raise RuntimeError
    return None
