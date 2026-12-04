def choose(items, flag):
    for item in items:
        try:
            action(item)
        finally:
            if flag:
                cleanup(item)
        following(item)
    return flag
