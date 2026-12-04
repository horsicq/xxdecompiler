while enabled:
    try:
        prepare()
    except ValueError:
        pass
after()
