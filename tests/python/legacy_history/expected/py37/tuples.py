def literal():
    return 3, 5, 7
def nested():
    return 11, (13, 17), 19
def branch(flag, consume):
    if flag:
        consume((23, 29, 31))
    else:
        consume((37, 41))
    return None
