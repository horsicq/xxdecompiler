def lookup(container, key, value):
    try:
        return container[key]
    except LookupError:
        container[key] = value
    return value
