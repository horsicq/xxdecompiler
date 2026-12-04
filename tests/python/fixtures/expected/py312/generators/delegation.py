def values(seq):
    result = (yield from seq)
    return result
