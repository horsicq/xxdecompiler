def collect(values):
    result = []
    for value in values:
        result.append(value)
    return result
def stop(values):
    for value in values:
        if not value:
            continue
        break
    else:
        return 3
    return 3
