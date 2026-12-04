def scan(items):
    for item in items:
        if item:
            break
        visit(item)
    else:
        empty()
        done()
        return None
    done()
    return None
