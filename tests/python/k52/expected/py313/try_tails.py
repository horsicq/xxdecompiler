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
    # CPython 3.13, first line 136; 132 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (reader)
    # 000006  LOAD_ATTR 1 (next + NULL|self)
    # 000026  CALL 0
    # 000034  STORE_FAST 1 (value)
    # 000036  LOAD_FAST 1 (value)
    # 000038  TO_BOOL
    # 000046  POP_JUMP_IF_FALSE 17 (to 84)
    # 000050  LOAD_FAST 0 (reader)
    # 000052  LOAD_ATTR 3 (format + NULL|self)
    # 000072  LOAD_CONST 1 (1)
    # 000074  CALL 1
    # 000082  RETURN_VALUE
    # 000084  NOP
    # 000086  RETURN_CONST 0 (None)
    # 000088  PUSH_EXC_INFO
    # 000090  LOAD_GLOBAL 4 (ValueError)
    # 000100  LOAD_GLOBAL 6 (TypeError)
    # 000110  BUILD_TUPLE 2
    # 000112  CHECK_EXC_MATCH
    # 000114  POP_JUMP_IF_FALSE 3 (to 124)
    # 000118  POP_TOP
    # 000120  POP_EXCEPT
    # 000122  RETURN_CONST 0 (None)
    # 000124  RERAISE 0
    # 000126  COPY 3
    # 000128  POP_EXCEPT
    # 000130  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 27 2c 00 ac 10 3f 03 be 01 3f 03
def retry_all(reader):
    while reader:
        try:
            value = reader.next()
            if value:
                reader.accept(value)
        except (ValueError, TypeError):
            reader.skip()
    reader.close()
