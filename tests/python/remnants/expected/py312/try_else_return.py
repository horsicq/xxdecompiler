def fetch(mapping, key):
    try:
        value = mapping[key]
    except KeyError:
        return None
    else:
        return value.convert()
