'Delegation inside a with body behind a plain branch.'
def f(self, guard):
    if self.pending:
        self.commit()
    with guard(self):
        (yield from self.data.values())
