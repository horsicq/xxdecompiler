def accept(action, manager):
    with manager:
        action(1)
    try:
        action(2)
    except:
        action(3)
        return None
