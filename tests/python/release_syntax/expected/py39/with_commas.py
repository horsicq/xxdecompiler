def probe(left, right):
    with left as a:
        with right as b:
            consume(a, b)
    return None
