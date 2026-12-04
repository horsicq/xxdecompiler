def open_selected(mode='r', **options):
    name = Dialog(**options).show()
    if name:
        return open(name, mode)
def build(options):
    made = factory(**options)
    if made:
        return made.finish(7)
