::  latom-spit: open a %lick port, wait for a client, and spit it an atom
::  of len bytes: zeros, then 0xab
/-  spider
/+  strandio
=,  strand=strand:spider
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ len=@ud] q.arg)
;<  ~  bind:m  (send-raw-card:strandio [%pass /spin %arvo %l %spin /latom])
;<  ~  bind:m  (sleep:strandio ~s5)
;<  ~  bind:m
  %-  send-raw-card:strandio
  [%pass /spit %arvo %l %spit /latom %noun (lsh [3 (dec len.dat)] 0xab)]
(pure:m !>(len.dat))
