::  latom-lss: +build:lss and +jam-shax against the formulas they jet
::
::    .slow is +lss as zuse has it without the hints. produces two
::    flags and the length: the proofs of .n pseudorandom bytes are the same, at their
::    length and five bytes past it, and so are the hashes of a jam.
::    with .big, for a message of .n bytes (in whole megabytes), too long
::    for the formula, the jets are checked against each other.
::
/-  spider
/+  strandio
=,  strand=strand:spider
=/  slow
  =,  blake:crypto
  |%
  ::
  ++  ctz
    |=  a=@
    ?<  =(0 a)  :: infinite!
    =|  i=@ud
    |-(?:(=(1 (cut 0 [i 1] a)) i $(i +(i))))
  ::
  ++  root
    |=  msg=octs
    ^-  @ux
    (blake3 32 msg)
  ::
  ++  build
    |=  msg=octs
    ^-  [root=@ux proof=(list @ux) pairs=(list (unit (pair @ux @ux)))]
    =|  =state:builder
    |-
    =/  off  (mul leaves.state 1.024)
    ?:  (lte p.msg off)
      (finalize:builder state)
    =/  leaf  [(min 1.024 (sub p.msg off)) (cut 3 [off 1.024] q.msg)]
    $(state (add-leaf:builder state leaf))
  ::
  ::  +builder: stateful core for computing proof data
  ::
  ++  builder
    =<
      |%
      ::
      ++  add-leaf
        |=  [=state leaf=octs]
        ^+  state
        ?>  (lte p.leaf 1.024)
        =/  =output:blake3  (chunk-output:blake3 leaves.state leaf)
        =|  height=@ud
        |-
        ?.  (has-tree state height)
          state(leaves +(leaves.state), trees (~(put by trees.state) height output))
        =/  l  (output-cv:blake3 (~(got by trees.state) height))
        =/  r  (output-cv:blake3 output)
        %=  $
          state   (add-pair state height l r)
          output  (parent-output:blake3 l r)
          height  +(height)
        ==
      ::
      ++  finalize
        |=  =state
        ^-  [root=@ux proof=(list @ux) pairs=(list (unit (pair @ux @ux)))]
        ?:  =(0 leaves.state)
          [(blake3 32 0^0) ~ ~]
        =^  root  state
          =/  height  (ctz leaves.state)
          =/  =output:blake3  (~(got by trees.state) height)
          =.  height  +(height)
          |-
          ?:  =(height (xeb leaves.state))
            [(output-cv:blake3 (set-flag:blake3 f-root:blake3 output)) state]
          ?.  (has-tree state height)
            $(height +(height))
          =/  l  (output-cv:blake3 (~(got by trees.state) height))
          =/  r  (output-cv:blake3 output)
          %=  $
            state   (add-pair state height l r)
            output  (parent-output:blake3 l r)
            height  +(height)
          ==
        =/  indices  ?:(=(0 leaves.state) ~ (gulf 0 (dec leaves.state)))
        [root (flop proof.state) (turn indices ~(get by pairs.state))]
      --
    |%
    +$  state
        $:  trees=(map @ud output:blake3)
            leaves=@ud
            proof=(list @ux)
            pairs=(map @ud (pair @ux @ux))
        ==
    ::
    ++  has-tree
      |=  [=state height=@ud]
      ^-  ?
      =(1 (cut 0 [height 1] leaves.state))
    ::
    ++  add-pair
      |=  [=state height=@ud l=@ux r=@ux]
      ^+  state
      ?:  (lth +(height) (met 0 leaves.state))
        =/  i  (sub leaves.state (add (mod leaves.state (bex +(height))) (bex height)))
        state(pairs (~(put by pairs.state) i [l r]))
      ?~  proof.state
        state(proof ~[r l])
      state(proof [r proof.state])
    --
  --
^-  thread:spider
|=  arg=vase
=/  m  (strand ,vase)
^-  form:m
=/  dat  ;;([~ n=@ big=?] q.arg)
?:  big.dat
  ::  too long for the formula: the tree's root is the message's hash,
  ::  each leaf has its place, and the jam is hashed as its atom is
  ::
  =/  msg  (rap 23 (reap (rsh [0 20] n.dat) (~(raw og n.dat) (bex 23))))
  =.  n.dat  (met 3 msg)
  =/  tre  (build:lss n.dat^msg)
  %-  pure:m
  !>  :+  ?&  =(root.tre (blake3:blake:crypto 32 n.dat^msg))
              =((lent pairs.tre) (div (add n.dat 1.023) 1.024))
              =((spine:lss n.dat^msg) [root proof]:tre)
          ==
        =((jam-shax [1 msg]) (shax (jam [1 msg])))
      n.dat
=/  msg  (~(raw og n.dat) (mul 8 n.dat))
=/  non  [msg n.dat msg]
%-  pure:m
!>  :+  ?&  =((build:lss n.dat^msg) (build:slow n.dat^msg))
            =((spine:lss n.dat^msg) [root proof]:(build:slow n.dat^msg))
            =((build:lss (add 5 n.dat)^msg) (build:slow (add 5 n.dat)^msg))
        ==
      =((jam-shax non) (shax (jam non)))
    n.dat
