def collect(values):
    (yield [item + 1 for item in values])
    (yield {item for item in values})
    (yield {item: item + 1 for item in values})
    return None
