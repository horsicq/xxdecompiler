def choose(manager, items):
    with manager:
        for item in items:
            if item:
                work(item)
        pass
    following()
