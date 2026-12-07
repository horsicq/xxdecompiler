'A constant-test loop whose handler breaks.'
def f(self, queue, empty):
    while 1:
        try:
            item = queue.get()
        except empty:
            break
        self.put(item)
    return 1
