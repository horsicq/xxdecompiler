def scan(items, next_item):
    for a in items:
        while True:
            b = next_item()
            if b == a:
                break
            if b:
                continue
            visit(b)
    return a
