def guarded(value, choose, unavailable):
    if unavailable:
        raise LookupError('not available')
    if choose:
        return value[0]
    return value[-1]
