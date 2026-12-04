def endings(rows, target):
    for row in rows:
        target.accept(row)
        if not not row:
            continue
    return target
