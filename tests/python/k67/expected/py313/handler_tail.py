def returning_handler(source, sink):
    try:
        item = source.pop()
    except IndexError:
        sink.note('empty')
        return None
    if item:
        sink.push(item)
        return None
    return None
def bare_return(source):
    if not source:
        return None
    try:
        first = next(iter(source))
    except StopIteration:
        return None
    if not first.ready():
        first.start(True)
        return None
    return None
def mixed_handlers(source, sink):
    try:
        value = source.read()
    except (KeyError, IndexError):
        sink.note('missing')
        return None
    except ValueError:
        raise
    sink.write(value)
    sink.close()
def true_else(path, opener, remover):
    try:
        handle = opener(path)
    except OSError as error:
        if error.errno == 2:
            raise KeyError(path)
        raise
    else:
        handle.close()
        remover(path)
        return None
def else_then_return(source, sink):
    try:
        value = source.read()
    except LookupError:
        sink.note('lookup')
    else:
        sink.write(value)
def documented_first(queue):
    'Finish the first waiting entry.'
    if not queue:
        return None
    try:
        head = next(iter(queue))
    except StopIteration:
        return None
    if not head.done():
        head.finish(True)
        return None
    return None
def counted_step(state, text, report):
    if state.index == 0:
        report('at the start')
        return None
    try:
        count = int(text or 1)
    except ValueError:
        report('bad count %s' % text)
        return None
    if count < 0:
        target = 0
    else:
        target = max(0, state.index - count)
    state.select(target)
def probe_address(lookup, finder, encode):
    if not hasattr(lookup, 'resolve'):
        return None
    try:
        address = lookup.resolve(lookup.name())
    except OSError:
        return None
    else:
        found = finder('scan', [encode(address)])
        if found:
            return found
        found = finder('scan', [encode('(%s)' % address)])
        if found:
            return found
        return None
def documented_else(path, opener, remover):
    'Remove one entry; a missing entry raises KeyError.'
    target = opener.join(path, str(path))
    try:
        handle = opener(target, 'rb+')
    except OSError as error:
        if error.errno == 2:
            raise KeyError('no entry %s' % path)
        raise
    else:
        handle.close()
        remover(target)
