def guarded(value, choose, unavailable):
    if unavailable:
        raise LookupError('not available')
    return value[0] if choose else value[-1]
