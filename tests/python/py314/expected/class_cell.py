class Base:
    pass
class Child(Base):
    def __init__(self, value):
        super().__init__()
        self.value = value
    def describe(self):
        return 'child'
