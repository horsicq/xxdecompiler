'K79 fixture (try_return): original examples; compiled, never executed.'
def owner_of(target, name, modules, lookup):
    for (label, module) in modules:
        if module is None:
            continue
        try:
            if lookup(module, name) is target:
                return label
        except AttributeError:
            continue
    return '__main__'
def first_number(texts, parse):
    for text in texts:
        try:
            value = parse(text)
            return value + 1
        except ValueError:
            continue
    return 0
def find_entry(table, keys, default):
    for key in keys:
        try:
            entry = table[key]
        except KeyError:
            continue
        try:
            if entry.live:
                return entry.value
        except AttributeError:
            continue
    return default
def lookup_any(mods, name, obj, strict):
    for (key, module) in mods:
        if strict:
            module.check()
        else:
            module.relax()
        try:
            if module.lookup(name) is obj:
                return key
        except AttributeError:
            continue
