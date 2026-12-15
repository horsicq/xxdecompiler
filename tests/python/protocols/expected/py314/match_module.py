subject = load()
match subject:
    case 0:
        result = 'zero'
    case [one, *tail] if one:
        result = tail
    case {'key': value, **rest}:
        result = value
    case _:
        result = None
sink(result)
