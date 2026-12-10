'K87: try statements with a bare handler as the body of while and for\x0aloops, and a for loop whose try suite breaks from an else arm. Compile only.'
def poll(queue, log):
    while True:
        try:
            log.append(queue.get())
        except:
            log.append(None)
def poll_until(queue, log):
    while queue.alive:
        try:
            if queue.ready:
                log.append(queue.get())
        except:
            log.append(None)
    log.append(queue)
def poll_forever(queue, log):
    while True:
        try:
            log.append(queue.get())
        except:
            log.append(None)
def scan(items, log):
    for item in items:
        try:
            if item.valid:
                log.append(item)
            else:
                break
            continue
        except:
            log.append(None)
            continue
    log.append(items)
def scan_named(items, log):
    for item in items:
        try:
            if item.valid:
                log.append(item.name)
                log.append(item)
            else:
                break
            continue
        except:
            log.append(None)
            continue
    return log
def retry(ready, attempt):
    while ready:
        try:
            ready = attempt(3)
        except:
            ready = False
    return 9
