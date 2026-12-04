for value in values:
    try:
        use(value)
    except ValueError:
        continue
after()
