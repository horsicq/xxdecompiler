# INCOMPLETE Python module; marked fallback bodies are not recovered source
def first_item(items):
    found = None
    for item in items:
        found = item
        break
    return found
def first_true(items):
    for item in items:
        if item:
            return item
        break
    return None
def nested_first(rows):
    # FALLBACK code object 3; creation site recovered; body unavailable
    # stack/creation-site shape is not safely representable
    ...
    # CPython 3.9, first line 22; 44 code bytes
    # 000000  LOAD_FAST 0 (rows) | 000002  GET_ITER | 000004  FOR_ITER 34 (to 40) | 000006  STORE_FAST 1 (row) | 000008  LOAD_FAST 1 (row) | 000010  GET_ITER | 000012  FOR_ITER 24 (to 38) | 000014  STORE_FAST 2 (cell) | 000016  LOAD_FAST 2 (cell) | 000018  POP_JUMP_IF_FALSE 32 (to 32) | 000020  LOAD_FAST 2 (cell) | 000022  ROT_TWO | 000024  POP_TOP | 000026  ROT_TWO | 000028  POP_TOP | 000030  RETURN_VALUE | 000032  POP_TOP | 000034  JUMP_ABSOLUTE 4 (to 4) | 000036  JUMP_ABSOLUTE 12 (to 12) | 000038  JUMP_ABSOLUTE 4 (to 4) | 000040  LOAD_CONST 0 (None) | 000042  RETURN_VALUE | 
def one_pass(log):
    while True:
        log.append('once')
        break
    log.append('after')
    return None
def one_pass_numeric(log):
    while True:
        log.append(1)
        break
    return None
def inner_once(rows, log):
    # FALLBACK code object 6; creation site recovered; body unavailable
    # inaccessible compiler epilogue is not the predicted suite boundary
    ...
    # CPython 3.9, first line 43; 28 code bytes
    # 000000  LOAD_FAST 0 (rows) | 000002  GET_ITER | 000004  FOR_ITER 18 (to 24) | 000006  STORE_FAST 2 (row) | 000008  LOAD_FAST 1 (log) | 000010  LOAD_METHOD 0 (append) | 000012  LOAD_FAST 2 (row) | 000014  CALL_METHOD 1 | 000016  POP_TOP | 000018  JUMP_ABSOLUTE 4 (to 4) | 000020  JUMP_ABSOLUTE 8 (to 8) | 000022  JUMP_ABSOLUTE 4 (to 4) | 000024  LOAD_CONST 0 (None) | 000026  RETURN_VALUE | 
def pop_entry(table):
    for key in table.keys():
        value = table[key]
        del table[key]
        return key, value
    raise KeyError
def checked(rows):
    for row in rows:
        assert row, 'empty row'
        assert row[0] == row[0]
    return None
def checked_tail(rows, flag):
    for row in rows:
        if flag:
            assert row, 'flag row'
        else:
            row = 1
    return flag
def until_found(node, limit):
    while not node.found:
        limit -= 1
        node = node.parent
    return node
def leaf_line(node):
    while not isinstance(node, int):
        if not node.children:
            return None
        node = node.children[0]
    return node
def skip_or_stop(a, b):
    # FALLBACK code object 12; creation site recovered; body unavailable
    # control-flow region is not a recovered branch/loop shape: backward jump/continue target
    ...
    # CPython 3.9, first line 88; 18 code bytes
    # 000000  LOAD_FAST 0 (a) | 000002  POP_JUMP_IF_FALSE 14 (to 14) | 000004  LOAD_FAST 1 (b) | 000006  POP_JUMP_IF_FALSE 10 (to 10) | 000008  JUMP_ABSOLUTE 0 (to 0) | 000010  LOAD_CONST 1 (False) | 000012  RETURN_VALUE | 000014  LOAD_CONST 2 (True) | 000016  RETURN_VALUE | 
def wait_forever(flag):
    if flag:
        while True:
            pass
    return flag
for value in (1, 2):
    assert value is not None, 'module row'
    assert value == value
