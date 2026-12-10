def descriptor(handle):
    if handle.ready:
        try:
            return handle.number()
        except ValueError:
            return -1
    else:
        return -1
def store(table, path, save):
    if table.stale:
        table.rebuild()
        if save:
            try:
                table.dump(path)
            except OSError:
                pass
    else:
        table = None
    return table
def save_tables(table, path, save, report):
    if table.stale:
        table.rebuild()
        if save:
            try:
                table.dump(path)
            except OSError as exc:
                report('cannot write %s', exc)
    else:
        table = table.cached()
    return table
def archive(target, objects, tool):
    if target.outdated(objects):
        target.prepare()
        if tool:
            try:
                target.run(tool)
            except RuntimeError as exc:
                raise ValueError(exc)
    else:
        target.skip()
    return None
