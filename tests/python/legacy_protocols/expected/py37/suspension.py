def exchange(value):
    received = (yield value)
    (yield received)
    return None
def delegate(values):
    result = (yield from values)
    return result
async def waiting(value):
    return await value
async def producing(value):
    (yield value)
    return
def generated(values):
    return (item + 1 for item in values if item)
