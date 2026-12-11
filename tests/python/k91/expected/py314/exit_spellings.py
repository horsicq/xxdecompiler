'K91 fixture: statements whose small exit block the compiler copies into every jump (compile only).'
def drop_entry(table, index):
    rows = table.rows()
    if 0 <= index < len(rows):
        del rows[index]
    else:
        raise ValueError('no row at position %d' % index)
def set_folder(box, folder):
    'Accept one of two folders.'
    if folder == 'inbox' or folder == 'sent':
        box.folder = folder
    else:
        raise ValueError('folder must be \'inbox\' or \'sent\': %s' % folder)
def ensure(path, fs):
    if not fs.exists(path):
        fs.make(path)
    elif fs.is_link(path) or fs.is_file(path):
        raise ValueError('cannot create %r' % path)
def flip(viewer, line):
    if viewer.stats:
        viewer.stats.reverse()
    else:
        print('nothing is loaded', file=viewer.stream)
    return 0
def toggle(window, event=None):
    state = window.zoom()
    if state is None:
        window.bell()
        return ('br' + 'eak')
    else:
        label = 'Restore' if state else 'Zoom'
        window.relabel(menu='options', label=f'''{label} Height''')
        return ('br' + 'eak')
def set_level(handler, level=None):
    handler.level = level if level is not None else handler.parent.default.level
def set_tag(parser, amount=1):
    parser.depth += amount
    parser.tag = '' if parser.depth == 0 else 'l' + str(parser.depth)
def throttle(link):
    size = link.buffered()
    if size >= link.high and not link.paused:
        link.paused = True
        link.transport.pause()
    elif size <= link.low:
        if link.paused:
            link.paused = False
            link.transport.resume()
            return None
        return None
def explicit_returns(viewer, line):
    if viewer.stats:
        viewer.stats.reverse()
        return None
    print('nothing is loaded', file=viewer.stream)
    return 1
def two_values(queue, item):
    if item is None:
        queue.close()
        return 'closed'
    queue.put(item)
    return 'queued'
def poll(reader):
    while 1:
        line = reader.get()
        if line == b'':
            raise ValueError('end of input')
        if not reader.match(line):
            continue
        return line
def forever(reader, sink):
    while True:
        chunk = reader.get()
        if not chunk:
            return None
        sink.add(chunk)
        continue
