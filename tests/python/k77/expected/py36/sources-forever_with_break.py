'A constant-test loop around a with statement that breaks.'
def f(self, lock):
    while 1:
        with lock:
            if self.done:
                break
            self.step()
    return None
