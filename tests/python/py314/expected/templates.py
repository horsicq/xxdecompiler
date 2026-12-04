def plain(value):
    return t'''value={value}'''
def converted(value):
    return t'''{{braces}} {value!r} {value!s} {value!a}'''
def formatted(value, width):
    return t'''{value:>{width}}'''
def expression(a, b):
    return t'''{(a + b)}'''
def debug(value):
    return t'''value={value!r}'''
