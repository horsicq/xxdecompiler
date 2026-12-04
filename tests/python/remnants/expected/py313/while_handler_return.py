def finish(pending, acquire, consume):
    while pending:
        try:
            value = acquire()
        except LookupError:
            return None
        pending = consume(value)
    return pending
