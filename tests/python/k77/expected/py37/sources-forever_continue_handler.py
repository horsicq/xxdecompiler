'A constant-test loop whose handler continues.'
def f(self, queue, empty):
    while 1:
        try:
            item = queue.get()
        except empty:
            continue
        self.put(item)
