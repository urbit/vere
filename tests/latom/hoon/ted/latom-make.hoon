::  latom-make: produce an atom of len bytes
/-  spider
/+  strandio
=,  strand=strand:spider
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ len=@ud] q.arg)
(pure:m !>(`@`(dec (bex (mul 8 len.dat)))))
