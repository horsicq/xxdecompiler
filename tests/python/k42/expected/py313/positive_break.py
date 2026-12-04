def first_differing(left, right):
    for (k, j) in zip(left, right):
        if k is not j:
            right = tuple(right)
            break
    else:
        right = left
        return right
    return right
def report_first(items, marker):
    for item in items:
        if item is not marker:
            print(item)
            break
    print('done', len(items))
    print('end', marker)
    return marker
def take_member(items, pool):
    for item in items:
        if item in pool:
            pool.discard(item)
            break
    else:
        return pool
    return pool
