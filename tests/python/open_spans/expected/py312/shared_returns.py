# INCOMPLETE Python module; marked fallback bodies are not recovered source
'Returns shared by protected and unprotected paths.'
def code_line(checker, item, lines):
    if checker.is_function(item):
        try:
            item = item.body
        except AttributeError:
            return None
    if lines is not None:
        if item is None:
            return lines + 1
        lines.note(item)
    return None
def plain_tail(checker, item, lines):
    if checker.is_function(item):
        try:
            item = item.body
        except AttributeError:
            return None
    if lines is not None:
        lines.note(item)
        return None
def scan_lines(checker, item, lines, start, pattern):
    if checker.is_function(item):
        try:
            item = item.body
        except AttributeError:
            return None
    if start is not None:
        if lines is None:
            return start + 1
        for start in range(start, len(lines)):
            if not pattern.match(lines[start]):
                continue
            return start
    return None
def unregister(loop, handle):
    if loop.closed():
        return False
    try:
        key = loop.selector.key(handle)
    except KeyError:
        pass
    else:
        mask, (reader, writer) = key.events, key.data
        mask &= ~loop.READ
        if not mask:
            loop.selector.remove(handle)
        else:
            loop.selector.change(handle, mask, (None, writer))
        if reader is not None:
            reader.cancel()
            return True
    return False
def lookup_flag(table, name):
    try:
        entry = table.find(name)
    except KeyError:
        pass
    else:
        entry.touch()
    return False
def lookup_state(table, name):
    try:
        entry = table.find(name)
    except KeyError:
        pass
    else:
        if entry.live:
            return True
    return False
def lookup_after(table, name):
    # FALLBACK code object 7; creation site recovered; body unavailable
    # source traversal visits name slot 2 before slot 1; continuation allocation order is unproven
    ...
    # CPython 3.12, first line 87; 96 code bytes
    # 000000  RESUME 0
    # 000002  NOP
    # 000004  LOAD_FAST 0 (table)
    # 000006  LOAD_ATTR 1 (NULL|self + find)
    # 000026  LOAD_FAST 1 (name)
    # 000028  CALL 1
    # 000036  STORE_FAST 2 (entry)
    # 000038  LOAD_FAST 2 (entry)
    # 000040  LOAD_ATTR 4 (live)
    # 000060  POP_JUMP_IF_FALSE 1 (to 64)
    # 000062  RETURN_CONST 2 (True)
    # 000064  RETURN_CONST 1 (False)
    # 000066  PUSH_EXC_INFO
    # 000068  LOAD_GLOBAL 2 (KeyError)
    # 000078  CHECK_EXC_MATCH
    # 000080  POP_JUMP_IF_FALSE 3 (to 88)
    # 000082  POP_TOP
    # 000084  POP_EXCEPT
    # 000086  RETURN_CONST 1 (False)
    # 000088  RERAISE 0
    # 000090  COPY 3
    # 000092  POP_EXCEPT
    # 000094  RERAISE 1
    # exception table: 12 encoded bytes (validated)
    # exception bytes +0: 82 11 21 00 a1 09 2d 03 ac 01 2d 03
