def collect(items, output):
    for item in items:
        try:
            output.append(item.convert())
        except OSError:
            try:
                if item.available():
                    output.append(item.name)
                    continue
                continue
            except OSError:
                continue
def handler_literal(probe):
    try:
        return probe.value
    except AttributeError:
        try:
            return probe.other
        except AttributeError:
            return False
