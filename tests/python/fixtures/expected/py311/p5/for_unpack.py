def scan(items):
    for (a, b) in items:
        visit(a, b)
    return None
