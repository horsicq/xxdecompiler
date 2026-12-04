def emit(items, ready, emit_all):
    for item in items:
        if emit_all or not ready(item):
            (yield item)
    return None
def iterate(pending, step):
    while pending:
        (yield from step(pending))
        pending = step.next()
