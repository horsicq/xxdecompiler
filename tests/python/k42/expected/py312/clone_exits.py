class Waiter:
    def refresh(self, event):
        if self.active:
            if self.active.window:
                self.open(False)
    def resume(self):
        if self._paused:
            if len(self._buffer) <= self._limit:
                self._paused = False
                self._transport.resume_reading()
    def notify(self):
        if not self._value:
            self._value = True
            for waiter in self._waiters:
                if waiter.done():
                    continue
                waiter.set_result(True)
            return None
        return None
def nested_guard(owner):
    item = owner.lookup()
    if item is not None:
        state = item.state
        state.discard(owner)
        if not state:
            item.commit()
def running(store, getpid):
    current, pid = store.pair
    if current is not None:
        if pid == getpid():
            return current
def three_terms(a, b, c, act):
    if a:
        if b:
            if c:
                act()
def either(a, b, act):
    if a or b:
        act()
        return None
    return None
