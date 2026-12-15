::  latom-edit: make an atom of len bytes in mars, take it apart and put
::  it back together
::
::    a  is len bytes: zeros, then 0xab
::    b  is a twice over
::    c  is len bytes from the middle of b, across the join
::    d  is b with four bytes sewn in
::    e  is d from the last byte of its first half
::
/-  spider
/+  strandio
=,  strand=strand:spider
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ len=@ud] q.arg)
=/  a=@  (lsh [3 (dec len.dat)] 0xab)
=/  b=@  (cat 3 a a)
=/  c=@  (cut 3 [(div len.dat 2) len.dat] b)
=/  d=@  (sew 3 [7 4 0xdead.beef] b)
=/  e=@  (rsh [3 (dec len.dat)] d)
%-  pure:m
!>  :*  (met 3 a)
        (met 3 b)
        (met 3 c)
        (met 3 d)
        (met 3 e)
        (cut 3 [7 4] d)
        (end 3 e)
        =(a (end [3 len.dat] b))
    ==
