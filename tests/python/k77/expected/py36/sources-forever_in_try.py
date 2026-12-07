'A constant-test loop is the body of a try statement.'
def f(self):
    try:
        while 1:
            self.popitem()
    except KeyError:
        pass
    return None
