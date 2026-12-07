'Every normal path of the loop body returns; the handler falls through to the next round.'
def f(tables, key, default):
    for table in tables:
        try:
            return table[key]
        except KeyError:
            pass
    return default(key)
