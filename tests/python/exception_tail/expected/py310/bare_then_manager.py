def accept(action, manager):
    try:
        action()
    except:
        action(1)
    with manager:
        action(2)
