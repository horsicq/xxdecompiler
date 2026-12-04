def loop_join(items, accept, emit):
    for item in items:
        if accept(item):
            if item is None:
                continue
            emit(item)
        else:
            emit(None)
        emit(17)
    return None
def callback(self, skip):
    if skip:
        return None
    if self.choice:
        (None or None or self.left)()
        return None
    (None or None or self.right)()
    return None
