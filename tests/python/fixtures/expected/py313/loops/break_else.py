def find(seq):
    for x in seq:
        if not x:
            continue
        break
    else:
        return None
    return x
