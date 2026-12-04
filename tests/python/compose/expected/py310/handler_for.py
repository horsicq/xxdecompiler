try:
    prepare()
except ValueError:
    for value in values:
        use(value)
after()
