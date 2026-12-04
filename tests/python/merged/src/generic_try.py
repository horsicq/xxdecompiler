def outer(value):
 try:
  def identity[T](item: T) -> T:
   return item
 except ValueError:
  return None
 return identity(value)
