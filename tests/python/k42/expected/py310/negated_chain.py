def check_month(month):
    if not 1 <= month <= 12:
        raise ValueError(month)
    return month
def bounded(level):
    if not 1 <= level <= 9:
        raise ValueError('bad level')
    return level
def check_range(n, k):
    assert 0 <= n < k
    return n
def check_message(year, month):
    assert 1 <= month <= 12, month
    return year
