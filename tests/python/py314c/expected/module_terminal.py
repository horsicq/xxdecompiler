try:
    from optional import feature
except ImportError:
    pass
labels = ['Side']
if ready() and level() < 0:
    class Side:
        pass
else:
    Side = base
