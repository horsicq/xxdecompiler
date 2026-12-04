# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
@first(1)
@space.second
def decorated(a=3, *args, **kw):
    return a

def defaults(a=1,b=2,c=3,d=4,e=5,f=6,g=7,h=8,i=9,j=10,k=11,l=12,m=13,n=14,o=15,p=16):
    return a + p

identity = lambda x: x
constant = lambda: (1, 2)
choose = lambda a, b, c=1: a if b else c

def returning():
    return lambda a=2, *args, **kw: a

def distinct_lines():
    return [lambda a: a,
            lambda a: a,
            lambda a: a+1]
