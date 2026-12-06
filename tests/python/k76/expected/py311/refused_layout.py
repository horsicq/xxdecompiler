'Compiler-made counterparts that differ from handler_layout.py in one layout fact.\x0a\x0aEach function compiles to the same ordinary instructions and exception-table\x0arows as a spelling the reducers would choose, except for the fact named in\x0aits comment. Compile-only fixture: nothing here is executed by the tests.\x0a'
def else_comprehension(items, first, second):
    try:
        first(0)
    except ValueError:
        second(1)
    else:
        kept = [item for item in items if item]
    return 9
class Pager:
    def __call__(self):
        self.setup()
        prompt = 'more'
        line = 0
        while 1:
            try:
                for index in range(line, line + self.size):
                    print(self.lines[index])
            except IndexError:
                return None
            else:
                line += self.size
                key = None
                while key is None:
                    key = input(prompt)
                    if key not in ('', 'q'):
                        key = None
                if key == 'q':
                    return None
