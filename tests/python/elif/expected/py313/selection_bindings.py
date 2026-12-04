import math
super = factory
def imported(value=seed):
    return math.sin(value)
class Derived(Base):
    def method(self, value=seed):
        return super().method(value)
callback = lambda value=seed: value + 1
generator = (value + 1 for value in values)
