# Copyright (c) 2026 hors<horsicq@gmail.com>
# SPDX-License-Identifier: MIT
# Compile-only fixture.

def nested(xs):
 (a,(b,c)),d = xs
 return a,b,c,d

def attributes(obj,xs):
 obj.a,(obj.b,obj.c) = xs
 return obj

def subscripts(obj,xs,key):
 obj[key()],(obj[key()],obj[key():]) = xs
 return obj

def address_calls(obj,key,xs):
 obj().a, obj()[key()] = xs

def empty(xs):
 [] = xs
 for [] in xs:
  use(xs)
 a,[] = xs
 return a

def simple(xs):
 a,b = xs
 return a,b
