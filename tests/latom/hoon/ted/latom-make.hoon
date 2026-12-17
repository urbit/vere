::  latom-make: produce an atom of len bytes
/-  spider
/+  strandio
=,  strand=strand:spider
::  +make: .n bytes, the last of them not zero: megabytes of noise, each
::  the same, joined and never held (+dec of a +bex is all in memory)
::
=/  make
  |=  n=@ud
  ^-  @
  ?:  =(0 n)  0
  =/  blk  (~(raw og 0xfa7) (bex 23))
  =/  meg  (rsh [0 20] (dec n))
  =/  res  (end [0 20] (dec n))
  %+  can  3
  :~  [(lsh [0 20] meg) (rap 23 (reap meg blk))]
      [res (end [3 res] blk)]
      [1 0xab]
  ==
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ len=@ud] q.arg)
(pure:m !>(`@`(make len.dat)))
