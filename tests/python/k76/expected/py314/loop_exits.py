'Infinite loops without protection: the exits and latches judged by the K76 exit proof.\x0a\x0aCompile-only fixture: nothing here is executed by the tests.\x0a'
def scan(text, position, multiline, illegal):
    result = ''
    start = position
    while True:
        char = text[position]
        if char == '"':
            if not multiline:
                return position + 1, result + text[start:position]
            position += 1
            continue
        if char == '\\':
            result += text[start:position]
            start = position
            continue
        if char in illegal:
            raise ValueError(text, position)
        position += 1
        continue
def poll(queue, effect, limit):
    count = 0
    while True:
        item = queue.get()
        if item is None:
            pass
            return count
        if count > limit:
            continue
        effect(item)
        count += 1
        continue
