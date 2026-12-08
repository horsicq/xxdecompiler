def serve(flag, poll, state):
    if flag:
        while 1:
            poll()
    else:
        state = 1
    return state
def guarded(flag, poll, state):
    if flag:
        while 1:
            try:
                poll()
            except OSError:
                state = 1
    else:
        state = 2
    return state
def forever(flag, poll, state):
    if flag:
        while 1:
            try:
                poll()
            except OSError:
                state = 3
    return state
