::  latom-fetch: GET a url through iris, produce the body length
/-  spider
/+  strandio
=,  strand=strand:spider
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ url=@t] q.arg)
;<  ~  bind:m  (send-request:strandio %'GET' url.dat ~ ~)
;<  rep=client-response:iris  bind:m  take-client-response:strandio
?>  ?=(%finished -.rep)
(pure:m !>(?~(full-file.rep 0 p.data.u.full-file.rep)))
