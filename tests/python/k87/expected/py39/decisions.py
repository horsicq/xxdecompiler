def refresh(entry, probe, stamp, size):
    try:
        info = probe(entry)
    except LookupError:
        info = None
    if (not info or (info[0] != stamp or info[1] != size)) and entry is not None:
        entry.reload()
    return None
def any_flag(first, second, third, sink):
    try:
        sink.open()
    except OSError:
        sink = None
    if first or (second or third):
        sink.write(first)
    return None
def nested_flag(first, second, third, fourth, sink):
    try:
        sink.open()
    except OSError:
        pass
    if (first or (second or third)) and fourth:
        sink.write(fourth)
    return None
def all_terms(items, lower, upper, report):
    for item in items:
        try:
            value = int(item)
        except ValueError:
            report(item)
            continue
        if value:
            if lower <= value:
                if not value > upper:
                    report(value)
    return None
