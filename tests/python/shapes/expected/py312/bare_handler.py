def bare_handler(action):
    try:
        action()
    except:
        return 23
    else:
        return 17
