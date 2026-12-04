def accept(action):
    try:
        action(1)
    except:
        action(2)
    try:
        action(3)
    finally:
        action(4)
