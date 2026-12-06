def f(rows, lock):
    with lock: pass
    for row in rows:
        try:
            load(row)
        except KeyError:
            break
        except ValueError:
            note(row)
    return None
