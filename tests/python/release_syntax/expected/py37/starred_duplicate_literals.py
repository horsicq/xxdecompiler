def probe(items, operation):
    operation(items, items, items)
    return (*items, 7, 7)
