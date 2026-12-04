# INCOMPLETE Python module; marked fallback bodies are not recovered source
'A test or a loop ends a try suite: its exits leave the protected range.'
def stop_pump(pump, report):
    try:
        pump.drain(wait=True)
        if not pump.idle():
            pump.schedule(report, None)
            return None
    except OSError as error:
        pump.fail(error)
    return None
def flush_ready(port):
    try:
        if port.state == 3:
            port.flush()
            return None
    except OSError as error:
        port.abort(error, 'flush')
    return None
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
    return None
def recall_selection(shell):
    try:
        chosen = shell.selection()
        if chosen and shell.before(chosen):
            shell.recall(chosen)
            return 'break'
    except Exception:
        pass
    shell.newline()
    return None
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
    else:
        return None
def cut_state(text):
    try:
        if text.before('first', 'mark'):
            return 'disabled'
    except LookupError:
        return 'disabled'
    else:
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
    # FALLBACK code object 11; creation site recovered; body unavailable
    # source traversal would change name/local/constant table order
    ...
    # CPython 3.10, first line 106; 50 code bytes
    # 000000  SETUP_FINALLY 12 (to 26)
    # 000002  LOAD_FAST 0 (reader)
    # 000004  LOAD_METHOD 0 (next)
    # 000006  CALL_METHOD 0
    # 000008  STORE_FAST 1 (value)
    # 000010  LOAD_FAST 1 (value)
    # 000012  POP_JUMP_IF_FALSE 10 (to 20)
    # 000014  POP_BLOCK
    # 000016  LOAD_CONST 1 (5)
    # 000018  RETURN_VALUE
    # 000020  POP_BLOCK
    # 000022  LOAD_CONST 2 (7)
    # 000024  RETURN_VALUE
    # 000026  DUP_TOP
    # 000028  LOAD_GLOBAL 1 (ValueError)
    # 000030  LOAD_GLOBAL 2 (TypeError)
    # 000032  BUILD_TUPLE 2
    # 000034  JUMP_IF_NOT_EXC_MATCH 24 (to 48)
    # 000036  POP_TOP
    # 000038  POP_TOP
    # 000040  POP_TOP
    # 000042  POP_EXCEPT
    # 000044  LOAD_CONST 3 (6)
    # 000046  RETURN_VALUE
    # 000048  RERAISE 0
def checked(reader):
    try:
        value = reader.next()
        if value:
            reader.accept(value)
            return None
    except (ValueError, TypeError):
        raise KeyError(reader)
    else:
        return None
def explicit_none(reader):
    try:
        value = reader.next()
        if value:
            return 5
    except (ValueError, TypeError):
        pass
    else:
        return None
    reader.rest()
    return None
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
    return None
