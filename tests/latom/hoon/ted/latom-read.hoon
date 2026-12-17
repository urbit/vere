::  latom-read: read a file from another ship's desk, produce its length
/-  spider
/+  strandio
=,  strand=strand:spider
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ who=@p des=@tas pax=path] q.arg)
;<  now=@da  bind:m  get-time:strandio
;<  =riot:clay  bind:m  (warp:strandio who.dat des.dat ~ %sing %x da+now pax.dat)
?~  riot  (strand-fail:strand %latom-read-none ~)
(pure:m !>((met 3 ;;(@ q.q.r.u.riot))))
