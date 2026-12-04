def guarded(flag, condition, step, done):
    if flag:
        while condition():
            step()
    else:
        done()
    return None
