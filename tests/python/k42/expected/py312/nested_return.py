def find_value(tokens):
    for token in tokens:
        for part in token:
            if not part.kind == 'value':
                continue
            return part.text
    return ''
def find_deep(groups):
    for group in groups:
        for row in group:
            for cell in row:
                if not cell:
                    continue
                return cell
    return None
def find_in_while(queue):
    while queue:
        batch = queue.pop()
        for item in batch:
            if not item.ready:
                continue
            return item
    return None
