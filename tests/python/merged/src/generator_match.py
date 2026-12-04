def choose(value):
 match value:
  case [a, b]:
   yield a
  case _:
   yield value
