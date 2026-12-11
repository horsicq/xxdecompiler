# INCOMPLETE Python module; marked fallback bodies are not recovered source
'K94 fixture: 3.14 loops around exception-protected suites (compile only).'
def first_key(table, keys):
    # FALLBACK code object 1; creation site recovered; body unavailable
    # control-flow region over exception-protected (try/except) code is not recovered
    ...
    # CPython 3.10, first line 7; 52 code bytes
    # 000000  LOAD_FAST 1 (keys)
    # 000002  GET_ITER
    # 000004  FOR_ITER 18 (to 42)
    # 000006  STORE_FAST 2 (key)
    # 000008  SETUP_FINALLY 7 (to 24)
    # 000010  LOAD_FAST 0 (table)
    # 000012  LOAD_FAST 2 (key)
    # 000014  BINARY_SUBSCR
    # 000016  POP_BLOCK
    # 000018  ROT_TWO
    # 000020  POP_TOP
    # 000022  RETURN_VALUE
    # 000024  DUP_TOP
    # 000026  LOAD_GLOBAL 0 (KeyError)
    # 000028  JUMP_IF_NOT_EXC_MATCH 20 (to 40)
    # 000030  POP_TOP
    # 000032  POP_TOP
    # 000034  POP_TOP
    # 000036  POP_EXCEPT
    # 000038  JUMP_ABSOLUTE 2 (to 4)
    # 000040  RERAISE 0
    # 000042  LOAD_FAST 0 (table)
    # 000044  LOAD_METHOD 1 (fallback)
    # 000046  LOAD_FAST 1 (keys)
    # 000048  CALL_METHOD 1
    # 000050  RETURN_VALUE
def skip_bad(rows, out):
    for row in rows:
        try:
            value = int(row)
        except ValueError:
            continue
        out.append(value)
    return out
def after_listing(items, limit):
    names = [item.name for item in items]
    while len(names) > limit:
        try:
            names.pop(0)
        except IndexError:
            pass
    return names
def poll(queue, sink):
    while queue:
        try:
            item = queue.pop()
        except IndexError:
            pass
        sink.append(queue)
    return sink
def gen_poll(queue, sink):
    while queue:
        try:
            item = queue.pop()
        except IndexError:
            pass
        (yield sink)
