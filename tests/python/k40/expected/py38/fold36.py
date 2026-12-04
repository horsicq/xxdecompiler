'Scalar constant expressions that the 3.6 peephole pass folds after code generation.'
def last(items):
    return items[-1]
def first_then_last(items):
    head = items[1]
    return head, items[-1]
def guarded(items):
    if items:
        return items[-1]
    return 0
def seconds(days):
    return days * 86400 + 3600
def repeated(items):
    return items[-1], items[-1], -2
def limits(value):
    return 2147483647, -2147483648, value
def texts(flag):
    if flag:
        return 'leftright'
    return '--------', b'===='
def mixed(value):
    pair = -1, 2
    wide = 1, -2.5, 'aaa', None
    return pair, wide, value
def bits(value):
    return value & -8, value | 1024, value ^ 4080
def default_minus(value, step=-1, scale=6.0):
    return value[::step], scale
def shared(value):
    a = value + 3600
    b = value - 3600
    c = -3600
    return a, b, c
def tail_not(owner, when):
    if when == 'MIDNIGHT' or when.startswith('W'):
        if not owner.utc:
            when = -1
    return when
