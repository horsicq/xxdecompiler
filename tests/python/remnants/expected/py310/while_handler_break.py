def prune(first, second, remove, split):
    while first and second:
        try:
            remove(first)
        except OSError:
            return None
        first, second = split(first)
