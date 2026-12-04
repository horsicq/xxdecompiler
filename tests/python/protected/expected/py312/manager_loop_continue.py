def choose(manager, items):
    with manager:
        for item in items:
            if item:
                continue
            work(item)
        pass
    following()
