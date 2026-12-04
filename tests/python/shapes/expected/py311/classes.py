class Container:
    class Entry:
        value = 107
    def method(self):
        class Local:
            value = 111
        return Local
def enclosing():
    class Local:
        class Inner:
            value = 113
    return Local
