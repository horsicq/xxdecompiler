'A constant-test loop that yields inside try, ended by the handler.'
def f(self):
    i = 0
    try:
        while 1:
            v = self[i]
            (yield v)
            i += 1
    except IndexError:
        return None
