def first_failure(items, action):
    for item in items:
        try:
            action(item)
        except:
            return 11
    return 17
def skip_failure(items, action):
    for item in items:
        try:
            action(item)
        except:
            continue
        action(11)
    return 17
