def probe(value):
    match value:
        case [item]:
            return item
        case _: return None
