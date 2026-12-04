def choose(manager, items):
    with manager:
        for item in items:
            if item is not None:
                work(item)
        pass
    following()
