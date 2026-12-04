def collect(values):
    for value in values:
        try:
            consume(value)
        except ValueError as error:
            if stop(error):
                break
            continue
    return None
