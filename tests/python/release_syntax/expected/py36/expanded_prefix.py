def probe(operation, head, tail):
    return operation(*(head,), *tail)
