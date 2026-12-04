def retry(pending, acquire, consume):
    while pending:
        try:
            value = acquire()
        except LookupError:
            continue
        consume(value)
        pending = False
