::  latom-http: eyre generator for the large-atom benchmarks
::
::    GET  /latom/get/<n>  responds with n bytes
::    PUT  /latom/put      responds with the length of the request body
::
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
|=  [[now=@da eny=@uvJ bek=beak] ~ ~]
|=  [authenticated=? =request:http]
^-  simple-payload:http
?:  ?=(?(%'PUT' %'POST') method.request)
  =/  len=@ud  ?~(body.request 0 p.u.body.request)
  =/  txt=@t   (crip (a-co:co len))
  [[200 ['content-type' 'text/plain']~] `[(met 3 txt) txt]]
=/  n=@ud  (scan (trip (rsh [3 11] url.request)) dem)
[[200 ['content-type' 'application/octet-stream']~] `[n (make n)]]
