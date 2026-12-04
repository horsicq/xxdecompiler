class Derived(Base):
    def method(self):
        return super().method()
    class Nested:
        def owner(self):
            return __class__
