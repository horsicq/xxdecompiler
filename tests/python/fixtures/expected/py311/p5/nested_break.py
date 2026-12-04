def scan(left, right):
    for a in left:
        for b in right:
            if a == b:
                break
            visit(a, b)
        after(a)
    return None
