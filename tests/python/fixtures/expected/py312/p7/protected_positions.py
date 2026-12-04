def collect(values):
    result = []
    for row in values:
        try:
            result.append([x for x in row])
        except Exception as error:
            result.append([y for y in recover(error)])
            continue
    return result
