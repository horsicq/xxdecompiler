if first:
    one()
else:
    def opaque(value=seed):
        with value:
            try:
                action()
            finally:
                if value:
                    cleanup()
    if second:
        two()
    elif third:
        three()
    else:
        four()
finish()
