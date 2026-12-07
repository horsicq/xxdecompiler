'A bound handler inside a finally suite, followed by more of the suite.'
def f(self, stream):
    try:
        stream.run()
    finally:
        try:
            stream.close()
        except OSError as error:
            self.log(error)
        self.done()
