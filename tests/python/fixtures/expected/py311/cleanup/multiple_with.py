def run(a, b):
    with a as x:
        with b as y:
            consume(x, y)
