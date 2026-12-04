'While loops whose condition starts with a negation.'
def serve(self):
    self.one()
    while not self.closed:
        self.one()
def drain(self, queue):
    while not queue.empty() and self.live:
        self.one(queue)
def settle(self, state):
    while not state.ready and not state.failed:
        self.one(state)
def refill(self, value):
    while not value:
        value = self.one(value)
    return value
