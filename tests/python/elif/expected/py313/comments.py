if first:
    one()
elif second:
    def opaque(value):
        with value:
            try:
                action()
            finally:
                if value:
                    cleanup()
else:
    three()
finish()
