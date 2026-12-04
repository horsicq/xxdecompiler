def collect(tokens):
    for token in tokens:
        if not token:
            continue
        record(token)
    return None
