def lookup_setting(scope, mapping, key, decode):
    value = encoded = None
    with scope:
        try:
            value = mapping.get(key)
        except AttributeError:
            value = None
        try:
            encoded = mapping.get(key.encode())
        except (AttributeError, TypeError):
            encoded = None
        if value is not None and encoded is not None:
            raise ValueError('ambiguous setting')
        if encoded is not None:
            value = decode(encoded)
    return value
