def values(f, g):
    return f((yield from g()))
