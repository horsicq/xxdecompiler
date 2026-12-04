def loop(seq):
    for x in seq:
        if x < 0:
            continue
        consume(x)
    return None
