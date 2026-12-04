# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
def f(obj,index,rhs):
 obj()[index()] += rhs()
 obj().field += rhs()
 a=b=rhs()
 x,(y,*z)=rhs()
 del a,b,obj().field,obj()[index()]
 return x,y,z
