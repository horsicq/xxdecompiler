'K101 fixture: top-tested while loops whose last statement is an if that leaves the loop.'
def advance(state, step):
    while state:
        state = step(state)
        if state > 3:
            pass
            return state
    return state
def drain(queue, done):
    while queue:
        waiter = queue.pop()
        if not done(waiter):
            waiter.wake()
            break
    print(queue)
    return None
def locate(node, wanted):
    while node is not None:
        node = node.parent
        if node.key is wanted:
            return node
def require(path, load):
    module = None
    while path:
        module = load(path, module)
        if not module:
            raise ImportError('missing ' + path)
    return module
def fill(reader, size):
    data = b''
    while not reader.eof:
        chunk = reader.read(size)
        if size < len(chunk):
            data += chunk[:size]
            pass
            return data
        if chunk:
            data += chunk
            pass
            return data
    return data
def collect(items, limit, log):
    seen = []
    while items and not items[-1]:
        seen.append(items.pop())
        if len(seen) >= limit:
            log(seen)
            pass
            return seen
    return seen
def nested(state, step, show):
    while state:
        state = step(state)
        if state > 3:
            for part in state:
                show(part)
            pass
            return state
    return state
