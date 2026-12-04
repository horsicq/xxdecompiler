def collect(values):
    for value in values:
        try:
            consume(value)
        except ValueError as error:
            if stop(error):
                return None
            continue
    return None
