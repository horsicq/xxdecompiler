def skip_marked(items, marked, report):
    for item in items:
        if item in marked:
            pass
        else:
            report(item)
        report(None)
    return None
def drain(queue, stop):
    while queue:
        if queue[0] is stop:
            pass
        elif queue[0] is None:
            continue
        elif len(queue) > 9:
            return 1
        queue.pop()
    return 0
def nested(rows, columns, emit):
    for row in rows:
        for column in columns:
            if row == column:
                pass
            else:
                emit(row, column)
            emit(column, row)
    return None
def pack(run, extra):
    return run(1, **{'mode': 'C'}, **extra)
def nest(extra):
    return (1, 2), extra
