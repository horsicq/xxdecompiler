def scan(next_item):
    while True:
        item = next_item()
        if item:
            break
    return item
