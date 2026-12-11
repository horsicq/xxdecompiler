'K95 fixture: slices in the cloned test of a compound while.'
def prefix_end(text, needle):
    size = len(needle) - 1
    while size and not text.endswith(needle[:size]):
        size -= 1
    return size
def strip_tail(line, n):
    while n > 0 and line[n - 1:n] in b' \x09\x0d':
        n = n - 1
    return n
def common(a, b, pre):
    while a[pre:] and (b[pre:] and a[pre] == b[pre]):
        pre += 1
    return pre
def control_index(line, n):
    while n > 0 and line[n - 1] in ' \x09':
        n = n - 1
    return n
