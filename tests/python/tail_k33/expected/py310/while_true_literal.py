'Constant loops whose literal leaves no constant slot behind.'
def drain(self):
    self.state = 'draining'
    while True:
        if self.step():
            return None
def pump(self, data):
    self.warn('partial write')
    while True:
        data = self.send(data)
        if not data:
            pass
            return data
def retry(self):
    self.label = 'retry'
    while True:
        if self.attempt('retry'):
            return self.label
def twice(self):
    self.mode = 'first'
    while True:
        if self.step('first'):
            break
    while True:
        if self.step('first'):
            return None
