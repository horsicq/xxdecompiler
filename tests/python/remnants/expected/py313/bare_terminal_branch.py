def launch(child, payload, mode, action, stop, wait):
    if child:
        try:
            if payload is None:
                action()
                return None
            action(payload)
        except:
            stop(71)
        return None
    if mode:
        return payload
    while True:
        result = wait()
        if result.pending:
            continue
        return result.value
