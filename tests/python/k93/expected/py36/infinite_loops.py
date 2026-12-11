def clear(self):
    try:
        while 1:
            self.pop()
    except KeyError:
        pass
    return None
def clear2(self):
    try:
        while 1:
            self.pop()
    except KeyError:
        pass
    return 5
def q0():
    while 1:
        with a:
            print('inside while with')
def q1(x):
    try:
        while 1:
            x = f(x)
            if x:
                break
    except KeyError:
        pass
    return x
def q2():
    while 1:
        try:
            f()
        except E:
            pass
def drain(q):
    while 1:
        try:
            item = q.get()
        except Empty:
            break
        handle(item)
    return None
def drain_return(q):
    while 1:
        try:
            item = q.get()
        except Empty:
            return None
        handle(item)
def drain_finally(q):
    while 1:
        try:
            item = q.get()
        finally:
            q.done()
        handle(item)
