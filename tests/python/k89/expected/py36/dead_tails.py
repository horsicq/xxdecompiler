'K89: statements behind a raise in the same suite (3.6-3.8 keep them).'
def check(value, strict):
    if value:
        if not strict:
            raise ValueError('value')
            value = 0
    return value
def stop(log):
    raise RuntimeError(log)
    log.append(1)
    return None
