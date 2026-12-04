def consume(values):
    try:
        for value in values:
            use(value)
    finally:
        cleanup(values)
