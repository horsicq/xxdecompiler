def accept(items, action):
    for item in items:
        try:
            action(item)
        except:
            continue
        action(None)
    return None
