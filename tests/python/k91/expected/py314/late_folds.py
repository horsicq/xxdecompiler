'K91 fixture: constants the 3.14 compiler folds after code generation (compile only).'
import sys
CHUNK = (1 << 18)
WINDOW = (1 << 17)
THIRD = (1 / 3)
RULE = ('-' * 40)
RATIO = (1.2360679774997898 / 2)
PADDING = (b'\x00' * 8)
def banner(text):
    print('title', text)
    print('======================================================================')
    return text + 1048576
def bounded(value, weight):
    if value >= (1 << 64):
        raise ValueError('too large')
    return (15 / 16) * (1.0 - weight * weight)
def prompt(ask):
    message = ('File must be saved\x0a' + '     Save now?')
    return ask(message, (1 << 16))
def report(stream):
    'Print a framed line.'
    print(('-' * 40), file=stream)
    print('status', stream, file=stream)
    print(('-' * 40), file=stream)
def literals(stream):
    print('status', stream)
    return '----', 65536, 0.5
def first_constant(flag):
    limit = (1 << 20)
    return flag, limit
__all__ = 'banner', 'bounded'
