def probe(get):
    if (item := get()):
        return item
    return None
