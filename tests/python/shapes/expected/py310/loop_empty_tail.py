def endings(rows, target):
    for row in rows:
        target.accept(row)
        if row:
            continue
    return target
