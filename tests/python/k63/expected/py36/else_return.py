def f(table, key, scale):
    try:
        entry = table[key]
    except KeyError:
        raise ValueError(key)
    else:
        return entry.render(scale)
