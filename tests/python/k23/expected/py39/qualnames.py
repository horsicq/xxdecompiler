if enabled:
    def chosen(value=4):
        return value + 1
else:
    def alternative(value):
        return value - 1
def factory(seed):
    class Product:
        def read(self, other=2):
            return other
    return Product
