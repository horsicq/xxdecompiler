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
    # FALLBACK code object 14; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.12, first line 136; 120 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (reader)
    # 000006  LOAD_ATTR 1 (NULL|self + next)
    # 000026  CALL 0
    # 000034  STORE_FAST 1 (value)
    # 000036  LOAD_FAST 1 (value)
    # 000038  POP_JUMP_IF_FALSE 17 (to 74)
    # 000040  LOAD_FAST 0 (reader)
    # 000042  LOAD_ATTR 3 (NULL|self + format)
    # 000062  LOAD_CONST 1 (1)
    # 000064  CALL 1
    # 000072  RETURN_VALUE
    # 000074  NOP
    # 000076  RETURN_CONST 0 (None)
    # 000078  PUSH_EXC_INFO
    # 000080  LOAD_GLOBAL 4 (ValueError)
    # 000090  LOAD_GLOBAL 6 (TypeError)
    # 000100  BUILD_TUPLE 2
    # 000102  CHECK_EXC_MATCH
    # 000104  POP_JUMP_IF_FALSE 3 (to 112)
    # 000106  POP_TOP
    # 000108  POP_EXCEPT
    # 000110  RETURN_CONST 0 (None)
    # 000112  RERAISE 0
    # 000114  COPY 3
    # 000116  POP_EXCEPT
    # 000118  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 22 27 00 a7 0f 39 03 b8 01 39 03
def retry_all(reader):
    while reader:
        try:
            value = reader.next()
            if value:
                reader.accept(value)
        except (ValueError, TypeError):
            reader.skip()
    reader.close()
