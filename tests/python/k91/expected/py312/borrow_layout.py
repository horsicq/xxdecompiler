'K91 fixture: 3.14 borrowed local loads that depend on hidden blocks and source lines (compile only).'
def blank(value):
    if value == 'unknown':
        return '' if True else None
    return value
def lookup(mapping, key, default=None):
    if key in mapping:
        return mapping[key]
    return default
def unwrap(other):
    if isinstance(other, list):
        return other.data
    return other
def prefer(value, fallback):
    if value is None:
        return fallback
    return value
def first_arm(value):
    if value == 'unknown':
        return value
    return '' if True else None
def attribute_arms(value, other):
    if value.b:
        return other.a
    return value.c
def two_statements(value, other):
    if value == 'q':
        return other
    return 1
def present(store, key):
    try:
        item = store.data[key]()
    except KeyError:
        return False
    else:
        return item is not None
def attribute_after(store, key, item):
    try:
        store.data[key]()
    except KeyError:
        return False
    return item.value
def long_after(store, key):
    try:
        item = store.data[key]()
    except KeyError:
        return False
    store.touch()
    return item.value
def in_else(store, key):
    try:
        item = store.data[key]()
    except KeyError:
        return False
    else:
        return item is not None
def kernels():
    scale = pi / 4
    density = lambda t: scale * cos(t)
    total = lambda t: 1 + sin(scale * t)
    return density, total
def share(owner, fd):
    copy = os.dup(fd)
    def send(conn, pid):
        reduction.send(conn, copy, pid)
    def close():
        os.close(copy)
    owner.ident = registry.register(send, close)
def mailboxes(tokens):
    return [x
     for x in tokens
     if x.kind in ('mailbox', 'invalid-mailbox')]
def optional(actions):
    return [action
     for action in actions
     if action.flags]
def names(actions):
    return [action.name for action in actions]
def nested(groups):
    return [item.name for group in groups for item in group.items]
def one_line(actions, prefix):
    kept = [line for line in actions if not line.startswith(prefix)]
    return kept, prefix
