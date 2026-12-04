def reused_key(value, active):
    if active:
        result = {'alpha': value, 'omega': 29}
    else:
        result = {'alpha': 31, 'omega': value}
    return result, 'alpha'
