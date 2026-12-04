if enabled:
    try:
        prepare()
    except ValueError:
        pass
else:
    finish()
after()
