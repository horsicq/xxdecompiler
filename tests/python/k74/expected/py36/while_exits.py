def f(queue):
    while queue:
        try:
            item = queue.pop()
            if item is None:
                continue
            if stop(item):
                break
            return use(item)
        except IndexError:
            break
    return None
