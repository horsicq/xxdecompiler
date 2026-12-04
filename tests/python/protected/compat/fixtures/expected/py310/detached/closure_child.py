try:
    import _missing_optional_backend
except ImportError:
    pass
else:
    pass
def make(step):
    total = step
    def add(n):
        nonlocal total
        total += n
        return total
    return add
def broken(seed):
    try:
        import _also_missing_backend
    except ImportError:
        pass
    else:
        pass
    count = seed
    def bump(n):
        nonlocal count
        count += n
        return count
    return bump
