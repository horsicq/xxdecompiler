# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
class Derived(Base):
 def method(self):
  return super().method()
 class Nested:
  def owner(self):
   return __class__
