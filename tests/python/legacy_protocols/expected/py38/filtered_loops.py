def emitted(rows):
    for item in rows:
        if item is not None:
            (yield item + 13)
    return None
def selected(rows):
    for item in rows:
        if item and ready(item):
            (yield item)
    return None
def explicit_continue(rows):
    for item in rows:
        if not item:
            continue
        (yield item)
    return None
