def close(self):
    try:
        super().close()
    finally:
        if self.fp:
            self._close_conn()
def close2(self):
    try:
        g()
    finally:
        h()
def close3(self):
    try:
        g()
    finally:
        if self.fp:
            h()
        k()
def do_add(self, line):
    if self.stats:
        try:
            self.stats.add(line)
        except OSError as e:
            print(e)
    else:
        print(2)
    return 0
def do_add2(self, line):
    if self.stats:
        try:
            self.stats.add(line)
        except OSError:
            print(1)
    else:
        print(2)
    return 0
def t_a(self, x):
    if x:
        try:
            g()
        except OSError as e:
            print(e)
        except KeyError:
            pass
    else:
        h()
    return 0
def t_b(self, x):
    if x:
        try:
            g()
        except OSError as e:
            return e
    else:
        h()
    return 0
def t_c(self, x):
    if x:
        try:
            g()
        except OSError as e:
            print(e)
        else:
            k()
    else:
        h()
    return 0
def t_d(self, x):
    for i in x:
        if i:
            try:
                g()
            except OSError as e:
                print(e)
        else:
            h()
    return None
def t_e(self, x):
    if x:
        try:
            g()
        except OSError as e:
            print(e)
    elif x > 1:
        h()
    return None
