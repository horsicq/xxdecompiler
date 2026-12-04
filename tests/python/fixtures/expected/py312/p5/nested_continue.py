def scan(left, right):
    for a in left:
        if a:
            continue
        for b in right:
            if b:
                continue
            visit(a, b)
    return None
