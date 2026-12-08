def serve(flag, poll, state):
    if flag:
        while True:
            poll()
    else:
        state = 1
    return state
def guarded(flag, poll, state):
    if flag:
        while True:
            try:
                poll()
            except OSError:
                state = 1
    else:
        state = 2
    return state
def forever(flag, poll, state):
    if flag:
        while True:
            try:
                poll()
            except OSError:
                state = 3
    return state
