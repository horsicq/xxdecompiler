def exhaust(items, action):
    for item in items:
        try:
            action(item)
        except LookupError:
            break
    else:
        action(11)
    return 17
