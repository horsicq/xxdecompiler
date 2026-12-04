def launch(child, payload, mode, action, stop, wait):
    if child:
        try:
            if payload is None:
                action()
            else:
                action(payload)
                return None
            return None
        except:
            stop(71)
            return None
    if mode:
        return payload
    while 71:
        result = wait()
        if result.pending:
            continue
        return result.value
