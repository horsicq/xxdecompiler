def f(probe, other):
    while probe():
        if probe():
            continue
        probe(2)
    return None
