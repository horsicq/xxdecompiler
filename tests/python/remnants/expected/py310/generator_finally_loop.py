def drain(queue, step, close):
    try:
        while queue:
            (yield from step(queue))
    finally:
        while queue:
            action, item = queue.pop()
            if action:
                close(item)
