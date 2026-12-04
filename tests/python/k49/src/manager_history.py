# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

def manager_sequential(a,b,xs,obj):
 with a:
  obj.x,obj.y = xs
 with b:
  obj.x,obj.y = xs

def manager_three(a,b,c,xs,obj):
 with a:
  obj.x,obj.y = xs
 with b:
  obj.x,obj.y = xs
 with c:
  obj.x,obj.y = xs

def manager_nested(a,b,xs,obj):
 with a:
  with b:
   obj.x,obj.y = xs

def manager_post_tuple(a,b,xs,obj):
 with a:
  obj.x,obj.y = xs
 with b:
  pass
 return (0,1,2,3,4,5,6,7,8,9,10)

def manager_one_post_tuple(a,xs,obj):
 with a:
  obj.x,obj.y = xs
 return (0,1,2,3,4,5,6,7,8,9,10)
