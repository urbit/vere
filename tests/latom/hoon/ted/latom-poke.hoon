::  latom-poke: poke [who %hood] with a %helm-hi of len bytes
/-  spider
/+  strandio
=,  strand=strand:spider
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ who=@p len=@ud] q.arg)
;<  ~  bind:m  (poke:strandio [who.dat %hood] %helm-hi !>(`@t`(dec (bex (mul 8 len.dat)))))
(pure:m !>(len.dat))
