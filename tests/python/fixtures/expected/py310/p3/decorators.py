@outer(1)
@inner
class A(Base, metaclass=Meta):
    __doc__ = 'class docs'
    @staticmethod
    def f(x=1):
        return x
