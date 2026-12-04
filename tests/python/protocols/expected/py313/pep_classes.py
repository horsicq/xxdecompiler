class Box[T]:
    value: T
    def get(self) -> T:
        return self.value
class Derived[T: Base](Base[T], metaclass=Meta):
    def get(self, value: T) -> T:
        return value
