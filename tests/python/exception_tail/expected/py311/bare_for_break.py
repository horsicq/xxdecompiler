def accept(items, action):
    for item in items:
        try:
            action(item)
        except:
            break
    return None
