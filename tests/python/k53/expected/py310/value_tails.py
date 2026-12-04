def restore(self, state):
    object.__setattr__(self, 'mode', Mode(state['mode']) if 'mode' in state else Mode.unknown)
def report(log, value):
    log.write(value, str(value) if value else 'empty')
class Mode:
    unknown = 0
    def __init__(self, value):
        self.value = value
