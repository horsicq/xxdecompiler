'K91 fixture: constants the 3.14 compiler folds after code generation (compile only).'
import sys
CHUNK = 262144
WINDOW = 131072
THIRD = 0.33333333333333331
RULE = '----------------------------------------'
RATIO = 0.6180339887498949
PADDING = b'\x00\x00\x00\x00\x00\x00\x00\x00'
def banner(text):
    print('title', text)
    print('======================================================================')
    return text + 1048576
def bounded(value, weight):
    if value >= 0x10000000000000000:
        raise ValueError('too large')
    return 0.9375 * (1.0 - weight * weight)
def prompt(ask):
    message = 'File must be saved\x0a     Save now?'
    return ask(message, 65536)
def report(stream):
    'Print a framed line.'
    print('----------------------------------------', file=stream)
    print('status', stream, file=stream)
    print('----------------------------------------', file=stream)
def literals(stream):
    print('status', stream)
    return '----', 65536, 0.5
def first_constant(flag):
    limit = 1048576
    return flag, limit
__all__ = 'banner', 'bounded'
