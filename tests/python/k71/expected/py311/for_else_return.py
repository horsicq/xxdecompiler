def converted_result(items, action, convert):
    for item in items:
        try:
            data = action(item)
        except LookupError:
            continue
        else:
            if data:
                value = convert(data)
            else:
                value = None
            if value is None:
                continue
            return value, item
    raise ValueError('no result')
