'K48: conditional values whose store/return continuation is copied into both arms.'
import sys
class Decoder:
    def setstate(self, state):
        state = state[1]
        if state == 0:
            self.decoder = str.lower if sys.byteorder == 'big' else str.upper
            return None
        if state == 1:
            self.decoder = str.upper if sys.byteorder == 'big' else str.lower
            return None
        raise ValueError('no marker')
    def value(self):
        if self.special():
            if self.signal():
                raise ValueError('signal')
            text = '-nan' if self.sign else 'nan'
        else:
            text = str(self)
        return float(text)
    def pick(self, a, b):
        if a:
            result = [1, b]
            return result
        if b:
            result = 2, a
            return result
        result = None
        return result
def choose(table, key, flag):
    if flag:
        table[key] = key.upper()
        return None
    table[key] = key.lower()
