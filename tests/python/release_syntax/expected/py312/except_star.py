def probe(action):
    try:
        action()
    except* ValueError:
        recover()
