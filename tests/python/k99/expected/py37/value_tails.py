def smaller(first, second):
    return first or (first if first < second else second)
def hex_digit(code, digit):
    return digit(code) or (48 <= code <= 57 or 97 <= code <= 102)
def in_window(value, low, high):
    return value is None or low <= value < high
def pick(flag, left, right):
    return flag and (left if right else 3)
def middle_chain(a, b, c):
    return a or (b < c < 3 or c)
def stored(flag, left, right):
    value = flag or (left if right else 3)
    return value
