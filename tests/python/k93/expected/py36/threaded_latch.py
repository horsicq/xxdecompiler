def f1(entries, d):
    for e in entries:
        try:
            c = d[e]
        except KeyError:
            continue
        g(c)
    return None
def f2(entries, d):
    for e in entries:
        if e:
            for s in e:
                try:
                    c = d[s]
                except KeyError:
                    continue
                g(c)
    return None
def f3(xs):
    for x in xs:
        try:
            g(x)
        except ValueError:
            pass
    return None
def f4(xs):
    for x in xs:
        try:
            g(x)
        except ValueError:
            break
    return None
def f5(entries, d):
    for e in entries:
        if e:
            try:
                c = d[e]
            except KeyError:
                continue
            g(c)
    return None
def f6(entries, d):
    for e in entries:
        if e:
            for s in e:
                g(s)
    return None
def f7(entries, d):
    if entries:
        for s in entries:
            try:
                c = d[s]
            except KeyError:
                continue
            g(c)
    return None
def f8(entries, d):
    for e in entries:
        if e:
            try:
                c = d[e]
            except KeyError:
                pass
    return None
def tail_test(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            g(v)
    return None
def tail_test_while(n, d):
    while n:
        n -= 1
        try:
            v = d[n]
        except KeyError:
            continue
        if v:
            g(v)
    return None
def tail_test_else(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            g(v)
            continue
        h(x)
    return None
def tail_test_in_try(xs, d):
    for x in xs:
        try:
            v = d[x]
            if v:
                g(v)
        except KeyError:
            pass
    return None
def tail_test_finally(xs, d):
    for x in xs:
        try:
            v = d[x]
        finally:
            h(x)
        if v:
            g(v)
def tail_with(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            with G(v):
                g(v)
def tail_finally_arm(xs, d):
    for x in xs:
        try:
            v = d[x]
        except KeyError:
            v = None
        if v:
            try:
                g(v)
            finally:
                h(v)
