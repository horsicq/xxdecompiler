def collect(values):
    return {x: y for x in values if x for y in expand(x) if y if valid(y)}
