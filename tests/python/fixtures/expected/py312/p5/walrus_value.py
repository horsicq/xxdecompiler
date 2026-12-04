def choose(f):
    value = (saved := f()) + saved
    return value
