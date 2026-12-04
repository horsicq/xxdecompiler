# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(g,a,b,c):
 g(*a)
 g(**b)
 g(*a,**b)
 g(1,*a,2,*b,c=3,**c)
 g(*(a,b))
 g(*[a,b])
 g(**{"x":a})
 return g(a,x=b)
