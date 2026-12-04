'A test or a loop ends a try suite: its exits leave the protected range.'
def stop_pump(pump, report):
    try:
        pump.drain(wait=True)
        if not pump.idle():
            pump.schedule(report, None)
            return None
    except OSError as error:
        pump.fail(error)
def flush_ready(port):
    try:
        if port.state == 3:
            port.flush()
            return None
    except OSError as error:
        port.abort(error, 'flush')
def version_numbers(parts, numbers):
    try:
        while parts:
            numbers.insert(0, int(parts.pop()))
    except ValueError:
        pass
    return numbers or [5]
def guarded_insert(editor, index, text):
    try:
        if editor.before(index, 'mark'):
            editor.bell()
            return None
    except LookupError:
        pass
    editor.insert(index, text)
def recall_selection(shell):
    try:
        chosen = shell.selection()
        if chosen and shell.before(chosen):
            shell.recall(chosen)
            return 'break'
    except Exception:
        pass
    shell.newline()
def route(state, link):
    try:
        if state == 1:
            link.open()
            return None
        if state == 2:
            link.flush()
            return None
        if state == 3:
            link.close()
            return None
    except OSError:
        link.reset()
        raise
def cut_state(text):
    try:
        if text.before('first', 'mark'):
            return 'disabled'
    except LookupError:
        return 'disabled'
    return text.default_state()
def lookup(table, key, loader):
    try:
        if table.has(key):
            return table.get(key, raw=True)
    except ValueError:
        loader.warn(key)
    return loader.load(key)
def describe(thing, formatter):
    try:
        if formatter.is_module(thing):
            return formatter.module(thing)
        if formatter.is_class(thing):
            return formatter.klass(thing)
        if formatter.is_routine(thing):
            return formatter.routine(thing)
    except AttributeError:
        pass
    return formatter.other(thing)
def pick_number(reader):
    try:
        value = reader.next()
        if value:
            return 5
    except (ValueError, TypeError):
        return 6
    else:
        return 7
def pick_inside(reader):
    try:
        value = reader.next()
        if value:
            return 5
        return 7
    except (ValueError, TypeError):
        return 6
def checked(reader):
    try:
        value = reader.next()
        if value:
            reader.accept(value)
            return None
    except (ValueError, TypeError):
        raise KeyError(reader)
def explicit_none(reader):
    try:
        value = reader.next()
        if value:
            return 5
        return None
    except (ValueError, TypeError):
        pass
    reader.rest()
def explicit_after(reader):
    try:
        value = reader.next()
        if value:
            return reader.format(1)
    except (ValueError, TypeError):
        pass
    return None
def retry_all(reader):
    while reader:
        try:
            value = reader.next()
            if value:
                reader.accept(value)
        except (ValueError, TypeError):
            reader.skip()
    reader.close()
