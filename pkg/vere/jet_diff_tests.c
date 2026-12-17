/// @file
///
/// Jets against their formulas: a differential test.
///
/// A family, below, names jet cores and has a generator: Hoon text that
/// compiles, in the ivory pill's kernel, to a gate from a seed to a
/// case: its operands, to show, and a list of traps, one for each of
/// the family's operations. Every trap runs twice under u3m_soft_top(),
/// each time on a road of its own: with the family's drivers live, and
/// with them off (`liv` cleared in the dashboard), so that the formulas
/// run. An operation can name the one core to take off instead: an
/// arithmetic formula is only practical over the other jets.
///
/// The two outcomes are compared. A jet reproduces its formula's crash,
/// fails non-deterministically, or punts:
///
///   - both return: the products must be equal;
///   - the formula exits (a deterministic crash): the jet must not
///     return. It may exit as well, or bail some other way;
///   - the formula returns: the jet must not exit. A bail of another
///     kind (%fail, %meme) is allowed, and counted;
///   - the formula fails some other way (out of memory, out of time):
///     nothing is concluded, and it is counted.
///
/// A trap whose runs both returned runs once more with the drivers live
/// on the home road, where a leak stays: that product must equal the
/// others, and a counting sweep after each family finds the leak.
///
/// Every driver of a family is called through a wrapper that counts. A
/// family fails if a driver was never called, or if an operation never
/// had two equal products: its test would have been vacuous. (The last
/// isn't asked of a family of fixed cases.)
///
/// Where a jet and its arm are known to differ and neither has been
/// changed, the generator keeps off those inputs, under a comment
/// marked XX that says what differs: take it out to see.
///
/// The generators count on the default loom: where both sides should
/// fail for want of room, a larger loom has room.
///
/// The cases are the same in every run. In the environment:
///
///   - JET_DIFF_FAM names the one family to run;
///   - JET_DIFF_LO is the first seed (default 1) and JET_DIFF_N the
///     number of cases (default: the family's own). Either one waives
///     the checks for a vacuous test;
///   - JET_DIFF_MIL is the timeout of a run in milliseconds (default
///     20,000), and JET_DIFF_LOOM the loom's size in bits of bytes
///     (default 28);
///   - JET_DIFF_TALLY=1 prints the outcomes and the time of each
///     operation, the calls of each driver, and every run that didn't
///     agree, allowed or not;
///   - JET_DIFF_SHOW=1 prints the operands of a case that differs;
///   - JET_DIFF_SWEEP=1 sweeps after every case, to find the one that
///     leaks; JET_DIFF_OPS=1 names each operation before it runs, to
///     find the one that brings the process down; JET_DIFF_ROOM=n
///     prints the home road's free words every n cases;
///   - JET_DIFF_LIST=1 runs nothing: it lists every core of the
///     kernel's kelvin that has a driver, with the family that tests
///     it, if any.
///   - JET_DIFF_CENSUS=1 runs nothing but the census (below): which
///     drivers the kernel reaches. JET_DIFF_CEN_MIL is a kick's budget
///     in milliseconds (default 100), JET_DIFF_CEN_DEP the unregistered
///     cores followed in a row (default 2); JET_DIFF_CEN_ALL=1 lists
///     every location reached, JET_DIFF_CEN_TRACE=1 each as explored.
///     JET_DIFF_CEN_WISH names Hoon to compile and look up in the
///     registry; with JET_DIFF_CENSUS, after the census, saying whether
///     it was explored.
///   - JET_DIFF_FUZZ=1 runs the census, then the fuzzer (below) on
///     every driver it reached: JET_DIFF_FUZ_N cases an arm (default
///     100), each run's budget JET_DIFF_FUZ_MIL (default 200 ms);
///     JET_DIFF_FUZ_ONLY a substring of the driver paths to fuzz, and
///     JET_DIFF_FUZ_CASE the one case to run. Each arm runs in a child
///     process, so that a crash is reported, with its case (on Windows,
///     which has no fork, in this one: a crash ends the run). The arms
///     whose random samples never pass the formula's checks are fuzzed
///     again from a seed (below), unless JET_DIFF_FUZ_SEED=0.
///
/// To try something by hand: JET_DIFF_TRY names a file of Hoon, a list
/// of traps (compiled after _lib_c, as the generators are), and
/// JET_DIFF_OFF the core to take off, as a path ("two/rep"). Each trap
/// runs both ways, and both outcomes are printed.

#include "noun.h"
#include "ivory.h"
#include "ur/ur.h"
#include "vere.h"

#include <time.h>
#include <unistd.h>
#ifndef U3_OS_windows
#include <sys/wait.h>
#endif

/* _fam: a family of jets.
*/
typedef struct {
  const c3_c*  nam_c;           //  name
  c3_h         num_h;           //  cases, by default
  c3_t         fix_t;           //  the cases are fixed: an operation
                                //  needn't ever return
  const c3_c** cor_c;           //  jet cores, as paths ("two/by"); 0 ends
  const c3_c** ops_c;           //  operations, in the generator's order
  const c3_c** off_c;           //  for each, the one core its formula's
                                //  run takes off; "" for all of them
  const c3_c*  gen_c;           //  generator: hoon of a gate, from a seed
                                //  to [operands traps], compiled after
                                //  _lib_c
} _fam;

/* _tal: outcomes of one operation.
*/
typedef struct {
  c3_d sam_d;                   //  both returned, the same
  c3_d exi_d;                   //  both exited
  c3_d bal_d;                   //  the jet bailed, not %exit
  c3_d non_d;                   //  the formula failed, not %exit
  c3_d bad_d;                   //  differences
  c3_d jet_d;                   //  microseconds in the runs with jets
  c3_d fol_d;                   //  ... and in the formula's
} _tal;

/* _lib_c: hoon ahead of every generator: a core of what they share.
*/
static const c3_c _lib_c[] =
  "=>\n"
  "|%\n"
  "++  r  |=  [a=* b=@]  ^-  @  (mod (mug [%r a]) b)\n"
  "++  deep  |=  [n=@ x=@]  ^-  *  ?:(=(0 n) x [0 $(n (dec n))])\n"
  "++  pool\n"
  "  ^-  (list *)\n"
  "  :~  0  1  2  114.115  136.618\n"
  "      0xc001.d00d.0000.b33f  0xc001.d00d.0001.2a3e\n"
  "      228.527  258.008  169.944  256.044  95.208  232.580  123.098  231.643\n"
  "      11.165  222.228  54.046  198.183  28.731  188.973\n"
  "      [0 0]  [1 2]  [2 1]  [[1 2] 3]  'abcdefghijklmnopqrstuvwxyz'\n"
  "      [228.527 1]  [258.008 1]  [1 169.944]  [1 256.044]\n"
  "      (deep 9 95.208)  (deep 9 232.580)\n"
  "  ==\n"
  "++  key\n"
  "  |=  s=*  ^-  *\n"
  "  =/  c  (r [s %c] 10)\n"
  "  =/  e  (r [s %deep] 3.000)\n"
  "  ?:  (lth e 2)  (deep 70 ?:(=(0 e) 228.527 258.008))\n"
  "  ?:  (lth c 3)  (r [s %a] 40)\n"
  "  ?:  (lth c 6)  (snag (r [s %p] (lent pool)) pool)\n"
  "  ?:  (lth c 7)  [(r [s %h] 4) (r [s %t] 4)]\n"
  "  (r [s %g] 100.000)\n"
  "++  wide  `(list @)`~[1 8 16 30 31 32 33 62 63 64 65 96 127 128 256]\n"
  "++  edge\n"
  "  |=  s=*  ^-  @\n"
  "  =/  p  (bex (snag (r [s %w] (lent wide)) wide))\n"
  "  =/  d  (r [s %d] 5)\n"
  "  ?:  =(0 d)  p\n"
  "  ?:  =(1 d)  (dec p)\n"
  "  ?:  =(2 d)  +(p)\n"
  "  ?:  =(3 d)  (add p (r [s %o] 1.000))\n"
  "  (sub p (min p (r [s %o] 1.000)))\n"
  "++  bits  |=  [s=* n=@]  ^-  @  ?:(=(0 n) 0 (~(raw og (mug [s %bits])) n))\n"
  "++  big\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %c] 8)\n"
  "  ?:  (lth c 3)  (edge s)\n"
  "  ?:  (lth c 5)  (bits s (r [s %n] 300))\n"
  "  ?:  (lth c 6)  (bits s (add 300 (r [s %n] 2.000)))\n"
  "  (r [s %small] 70)\n"
  "++  wee\n"
  "  |=  s=*  ^-  @\n"
  "  ?:  =(0 (r [s %c] 4))  (r [s %t] 4)\n"
  "  (r [s %u] 1.500)\n"
  "--\n";

/* tree: the +by and +in jets, on maps and sets of up to 900 keys (atoms
** whose mugs are equal in pairs, cells, deep nouns), and on trees that
** aren't maps or sets: out of order, arbitrary, vines, and nouns that
** aren't trees at all.
*/
static const c3_c* _tree_cor_c[] = {
  "two/by", "two/in",
  0
};

static const c3_c* _tree_ops_c[] = {
  "put:by", "del:by", "get:by", "has:by", "uni:by", "int:by",
  "dif:by", "bif:by", "gas:by", "key:by", "apt:by", "tap:by",
  "wyt:by", "uni:by self", "int:by self", "dif:by self", "all:by", "any:by",
  "jab:by", "rep:by", "run:by", "urn:by", "put:in", "del:in",
  "has:in", "uni:in", "int:in", "dif:in", "bif:in", "gas:in",
  "apt:in", "tap:in", "wyt:in", "uni:in self", "int:in self", "dif:in self",
  "rep:in", "run:in",
  0
};

static const c3_c* _tree_off_c[] = {
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "",
  0
};

static const c3_c _tree_gen_c[] =
  "=>\n"
  "|%\n"
  "++  size\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %z] 16)\n"
  "  ?:  (lth c 6)  (r [s %n] 6)\n"
  "  ?:  (lth c 11)  (r [s %n] 40)\n"
  "  ?:  (lth c 15)  (add 40 (r [s %n] 120))\n"
  "  (add 300 (r [s %n] 600))\n"
  "++  pairs\n"
  "  |=  [s=* n=@]  ^-  (list [* *])\n"
  "  ?:  =(0 n)  ~\n"
  "  (turn (gulf 1 n) |=(i=@ [(key [s i]) (r [s i %v] 3)]))\n"
  "++  mk  |=  l=(list [* *])  ^-  (tree (pair))  (~(gas by *(tree (pair))) l)\n"
  "++  bend\n"
  "  |=  [s=* a=(tree (pair))]  ^-  (tree (pair))\n"
  "  ?~  a  ~\n"
  "  =/  c  (r [s %b] 14)\n"
  "  ?:  =(0 c)  a(l r.a, r l.a)\n"
  "  ?:  =(1 c)  a(n [(key [s %k]) q.n.a])\n"
  "  ?:  =(2 c)  a(l [n.a ~ ~])\n"
  "  ?:  =(3 c)  a(r l.a)\n"
  "  ?:  (lth c 9)  a(l $(a l.a, s [s %l]))\n"
  "  a(r $(a r.a, s [s %r]))\n"
  "++  junk\n"
  "  |=  [s=* d=@]  ^-  (tree (pair))\n"
  "  ?:  |(=(0 d) =(0 (r [s %e] 5)))  ~\n"
  "  [[(key [s %k]) (r [s %v] 3)] $(s [s %l], d (dec d)) $(s [s %r], d (dec d))]\n"
  "++  vine\n"
  "  |=  [s=* d=@ w=?]  ^-  (tree (pair))\n"
  "  =|  a=(tree (pair))\n"
  "  |-  ^-  (tree (pair))\n"
  "  ?:  =(0 d)  a\n"
  "  =/  n  [(key [s d]) 0]\n"
  "  $(d (dec d), a ?:(w [n a ~] [n ~ a]))\n"
  "++  kt  |=  a=(tree (pair))  ^-  (tree *)  ?~  a  ~  [p.n.a $(a l.a) $(a r.a)]\n"
  "++  mash\n"
  "  |=  [s=* a=*]  ^-  *\n"
  "  ?:  |(?=(@ a) =(0 (r [s %m] 4)))\n"
  "    (snag (r [s %j] 5) `(list *)`~[0 7 [1 2] [[1 2] 0] [[0 0] 0 0]])\n"
  "  ?:  =(0 (r [s %d] 2))  [$(a -.a, s [s 2]) +.a]\n"
  "  [-.a $(a +.a, s [s 3])]\n"
  "++  cast  |=  a=*  ^-  (tree (pair))  !<((tree (pair)) [-:!>(*(tree (pair))) a])\n"
  "++  cass  |=  a=*  ^-  (tree *)  !<((tree *) [-:!>(*(tree *)) a])\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  k   (r [s %kind] 10)\n"
  "  =/  big  =(0 (r [s %big] 8))\n"
  "  =/  pa  (pairs [s %a] ?:(big (add 150 (r [s %na] 500)) (size [s %a])))\n"
  "  =/  a0  (mk pa)\n"
  "  =/  b0  ^-  (tree (pair))\n"
  "    ?:  =(0 (r [s %rel] 3))\n"
  "      (~(gas by a0) (pairs [s %e] (r [s %en] 6)))\n"
  "    (mk (pairs [s %b] ?:(big (add 150 (r [s %nb] 500)) (size [s %b]))))\n"
  "  =/  a=(tree (pair))\n"
  "    ?:  (lth k 4)  a0\n"
  "    ?:  (lth k 6)  (bend [s %ba] a0)\n"
  "    ?:  =(k 6)  (junk [s %ja] 8)\n"
  "    ?:  =(k 7)  (vine [s %va] (r [s %vd] 120) =(0 (r [s %vw] 2)))\n"
  "    ?:  =(k 8)  (cast (mash [s %ma] a0))\n"
  "    a0\n"
  "  =/  b=(tree (pair))\n"
  "    ?:  (lth k 5)  b0\n"
  "    ?:  =(k 5)  (bend [s %bb] b0)\n"
  "    ?:  =(k 6)  ?:(=(0 (r [s %jb] 2)) b0 (junk [s %jb] 8))\n"
  "    ?:  =(k 9)  (cast (mash [s %mb] b0))\n"
  "    b0\n"
  "  =/  sa=(tree *)  ?:(=(k 8) (cass (mash [s %ma] (kt a0))) (kt a))\n"
  "  =/  sb=(tree *)  ?:(=(k 9) (cass (mash [s %mb] (kt b0))) (kt b))\n"
  "  =/  x=*\n"
  "    ?:  &(?=(^ pa) =(0 (r [s %xx] 2)))  -:(snag (r [s %xi] (lent pa)) `(list [* *])`pa)\n"
  "    (key [s %x])\n"
  "  =/  v  (r [s %v] 3)\n"
  "  =/  c  (r [s %c] 5)\n"
  "  =/  g  (pairs [s %g] ?:(=(0 (r [s %gz] 3)) (add 64 (r [s %gn] 200)) (r [s %gn] 10)))\n"
  "  =/  h  (turn g |=([p=* q=*] p))\n"
  "  :-  [a b sa sb x v c g]\n"
  "  :~  |.((~(put by a) x v))\n"
  "      |.((~(del by a) x))\n"
  "      |.((~(get by a) x))\n"
  "      |.((~(has by a) x))\n"
  "      |.((~(uni by a) b))\n"
  "      |.((~(int by a) b))\n"
  "      |.((~(dif by a) b))\n"
  "      |.((~(bif by a) x))\n"
  "      |.((~(gas by a) g))\n"
  "      |.(~(key by a))\n"
  "      |.(~(apt by a))\n"
  "      |.(~(tap by a))\n"
  "      |.(~(wyt by a))\n"
  "      |.((~(uni by a) a))\n"
  "      |.((~(int by a) a))\n"
  "      |.((~(dif by a) a))\n"
  "      |.((~(all by a) |=(q=* ?>(?=(@ q) (lth q c)))))\n"
  "      |.((~(any by a) |=(q=* ?>(?=(@ q) (gte q c)))))\n"
  "      |.((~(jab by a) x |=(q=* [q v])))\n"
  "      |.((~(rep by a) |=([p=* q=*] [p q])))\n"
  "      |.((~(run by a) |=(q=* ?<(&(=(q 2) =(4 c)) [q v]))))\n"
  "      |.((~(urn by a) |=([p=* q=*] ?<(&(=(p 7) (lth c 2)) [q p]))))\n"
  "      |.((~(put in sa) x))\n"
  "      |.((~(del in sa) x))\n"
  "      |.((~(has in sa) x))\n"
  "      |.((~(uni in sa) sb))\n"
  "      |.((~(int in sa) sb))\n"
  "      |.((~(dif in sa) sb))\n"
  "      |.((~(bif in sa) x))\n"
  "      |.((~(gas in sa) h))\n"
  "      |.(~(apt in sa))\n"
  "      |.(~(tap in sa))\n"
  "      |.(~(wyt in sa))\n"
  "      |.((~(uni in sa) sa))\n"
  "      |.((~(int in sa) sa))\n"
  "      |.((~(dif in sa) sa))\n"
  "      |.((~(rep in sa) |=([p=* q=*] [p q])))\n"
  "      |.((~(run in sa) |=(p=* ?<(&(=(p 7) (lth c 2)) (mod (mug p) 7)))))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* math: the arithmetic of the first layer, each jet against its own
** formula over the others: a formula that counts runs on a small
** operand, beside atoms at the edges of 31, 32, 63 and 64 bits and
** atoms of up to 2,300 bits.
*/
static const c3_c* _math_cor_c[] = {
  "one/add", "one/dec", "one/div", "one/dvr", "one/gte", "one/gth",
  "one/lte", "one/lth", "one/max", "one/min", "one/mod", "one/mul",
  "one/sub", "one/cap", "one/mas", "one/peg",
  0
};

static const c3_c* _math_ops_c[] = {
  "add", "add small", "dec", "div", "dvr", "mod",
  "gte", "gth", "lte", "lth", "lth swap", "lth small",
  "max", "min", "mul", "mul small", "sub", "sub small",
  "cap", "cap small", "mas", "mas small", "peg", "peg small",
  0
};

static const c3_c* _math_off_c[] = {
  "one/add", "one/add", "one/dec", "one/div", "one/dvr", "one/mod",
  "one/gte", "one/gth", "one/lte", "one/lth", "one/lth", "one/lth",
  "one/max", "one/min", "one/mul", "one/mul", "one/sub", "one/sub",
  "one/cap", "one/cap", "one/mas", "one/mas", "one/peg", "one/peg",
  0
};

static const c3_c _math_gen_c[] =
  "=>\n"
  "|%\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  a  (big [s %a])\n"
  "  =/  b  ?:(=(0 (r [s %same] 6)) a (big [s %b]))\n"
  "  =/  x  (wee [s %x])\n"
  "  =/  y  ?:(=(0 (r [s %same] 5)) x (wee [s %y]))\n"
  "  =/  n  ?:(=(0 b) a (add (mul b x) (mod a b)))\n"
  "  :-  [a b x y n]\n"
  "  :~  |.((add x a))\n"
  "      |.((add x y))\n"
  "      |.((dec x))\n"
  "      |.((div a b))\n"
  "      |.((dvr n b))\n"
  "      |.((mod a b))\n"
  "      |.((gte a b))\n"
  "      |.((gth a b))\n"
  "      |.((lte a b))\n"
  "      |.((lth x a))\n"
  "      |.((lth a x))\n"
  "      |.((lth x y))\n"
  "      |.((max a b))\n"
  "      |.((min a b))\n"
  "      |.((mul x a))\n"
  "      |.((mul x y))\n"
  "      |.((sub a x))\n"
  "      |.((sub x y))\n"
  "      |.((cap a))\n"
  "      |.((cap x))\n"
  "      |.((mas a))\n"
  "      |.((mas x))\n"
  "      |.((peg a b))\n"
  "      |.((peg x y))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* bits: the second layer's jets on atoms, each against its own formula
** over the others: shifts, cuts and the rest at blocks of every size
** (most of them a byte or less, a few too wide to compute, where both
** sides must fail), bitwise logic, the mug and the noun orders, jam and
** cue, the last also on jams with a few bits flipped and on atoms that
** are no jam.
*/
static const c3_c* _bits_cor_c[] = {
  "two/bex", "two/can", "two/cat", "two/clz", "two/con", "two/ctz",
  "two/cut", "two/dis", "two/end", "two/ham", "two/hew/fun", "two/lsh",
  "two/met", "two/mix", "two/rap", "two/rep", "two/rev", "two/rig",
  "two/rip", "two/rsh", "two/sew", "two/swp", "two/xeb", "two/pow",
  "two/sqt", "two/mug", "two/muk", "two/dor", "two/gor", "two/mor",
  "two/jam", "two/cue", "two/mat", "two/rub",
  0
};

static const c3_c* _bits_ops_c[] = {
  "bex", "can", "can small", "cat", "cat small", "clz",
  "clz small", "con", "ctz", "ctz shifted", "cut", "cut small",
  "dis", "end", "end small", "ham", "hew", "hew small",
  "lsh", "lsh small", "met", "met small", "mix", "rap",
  "rap small", "rep", "rep small", "rev", "rev small", "rig",
  "rig small", "rip", "rip small", "rsh", "rsh small", "sew",
  "sew small", "swp", "swp small", "xeb", "pow", "sqt",
  "mug", "mug atom", "muk", "dor", "dor atoms", "gor",
  "mor", "jam", "cue", "cue bent", "cue any", "mat",
  "rub", "rub mat",
  0
};

static const c3_c* _bits_off_c[] = {
  "two/bex", "two/can", "two/can", "two/cat", "two/cat", "two/clz",
  "two/clz", "two/con", "two/ctz", "two/ctz", "two/cut", "two/cut",
  "two/dis", "two/end", "two/end", "two/ham", "two/hew/fun", "two/hew/fun",
  "two/lsh", "two/lsh", "two/met", "two/met", "two/mix", "two/rap",
  "two/rap", "two/rep", "two/rep", "two/rev", "two/rev", "two/rig",
  "two/rig", "two/rip", "two/rip", "two/rsh", "two/rsh", "two/sew",
  "two/sew", "two/swp", "two/swp", "two/xeb", "two/pow", "two/sqt",
  "two/mug", "two/mug", "two/muk", "two/dor", "two/dor", "two/gor",
  "two/mor", "two/jam", "two/cue", "two/cue", "two/cue", "two/mat",
  "two/rub", "two/rub",
  0
};

static const c3_c _bits_gen_c[] =
  "=>\n"
  "|%\n"
  "++  bloq\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %c] 160)\n"
  "  ?:  (lth c 120)  (r [s %b] 8)\n"
  "  ?:  (lth c 158)  (add 8 (r [s %b] 5))\n"
  "  ?:  =(c 158)  (snag (r [s %x] 6) `(list @)`~[31 32 33 63 64 65])\n"
  "  =/  e  (big [s %big])\n"
  "  ?:((lth e 34) (add e 34) e)\n"
  "++  step\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %c] 72)\n"
  "  ?:  (lth c 9)  0\n"
  "  ?:  (lth c 18)  1\n"
  "  ?:  (lth c 48)  (r [s %n] 70)\n"
  "  ?:  (lth c 71)  (r [s %n] 1.200)\n"
  "  =/  e  (edge [s %e])\n"
  "  ?:((lth e (bex 32)) (add e (bex 32)) e)\n"
  "++  atoms\n"
  "  |=  [s=* n=@]  ^-  (list @)\n"
  "  ?:  =(0 n)  ~\n"
  "  (turn (gulf 1 n) |=(i=@ (big [s i])))\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  a  (big [s %a])\n"
  "  =/  b  ?:(=(0 (r [s %same] 6)) a (big [s %b]))\n"
  "  =/  x  (wee [s %x])\n"
  "  =/  y  (wee [s %y])\n"
  "  =/  o  (bloq [s %o])\n"
  "  =/  u  (r [s %u] 8)\n"
  "  =/  p  (step [s %p])\n"
  "  =/  q  (step [s %q])\n"
  "  =/  t=bite  ?:(=(0 (r [s %t] 3)) o [o p])\n"
  "  =/  l  (atoms [s %l] (r [s %ln] 9))\n"
  "  =/  lp  (turn l |=(i=@ [(r [s i %st] 90) i]))\n"
  "  =/  k  (key [s %k])\n"
  "  =/  j  ?:(=(0 (r [s %kk] 4)) k (key [s %j]))\n"
  "  =/  w=*  (snag (r [s %w] 5) `(list *)`~[x [x y] [[1 x] 8 y] [0 0] [[x x] [y y] 64]])\n"
  "  =/  yek  (end [3 (r [s %kl] 40)] a)\n"
  "  =/  len  ?:(=(0 (r [s %lc] 6)) (r [s %ll] 40) (add (met 3 yek) (r [s %lp] 3)))\n"
  "  =/  syd  ?:(=(0 (r [s %sc] 5)) b (end 5 b))\n"
  "  =/  n=*  [k j l w ?:(=(0 (r [s %nn] 3)) [k j] a)]\n"
  "  =/  jim  (jam n)\n"
  "  =/  jum  (mix jim (lsh [0 (r [s %ja] +((met 0 jim)))] (r [s %jb] 4)))\n"
  "  :-  [a=a b=b x=x y=y o=o u=u p=p q=q t=t l=l k=k j=j w=w yek=yek len=len syd=syd jim=jim jum=jum]\n"
  "  :~  |.((bex x))\n"
  "      |.((can o lp))\n"
  "      |.((can u lp))\n"
  "      |.((cat o a b))\n"
  "      |.((cat u a b))\n"
  "      |.((clz t a))\n"
  "      |.((clz [u q] a))\n"
  "      |.((con a b))\n"
  "      |.((ctz a))\n"
  "      |.((ctz (lsh [0 (mul u x)] a)))\n"
  "      |.((cut o [p q] a))\n"
  "      |.((cut u [x q] a))\n"
  "      |.((dis a b))\n"
  "      |.((end t a))\n"
  "      |.((end [u q] a))\n"
  "      |.((ham a))\n"
  "      |.(((hew t a) w))\n"
  "      |.(((hew [u q] a) w))\n"
  "      |.((lsh t a))\n"
  "      |.((lsh [u q] a))\n"
  "      |.((met o a))\n"
  "      |.((met u a))\n"
  "      |.((mix a b))\n"
  "      |.((rap o l))\n"
  "      |.((rap u l))\n"
  "      |.((rep t l))\n"
  "      |.((rep [u q] l))\n"
  "      |.((rev o p a))\n"
  "      |.((rev u q a))\n"
  "      |.((rig t u))\n"
  "      |.((rig [u q] o))\n"
  "      |.((rip ?@(t t ?:(=(0 +.t) -.t t)) a))\n"
  "      |.((rip [u +(q)] a))\n"
  "      |.((rsh t a))\n"
  "      |.((rsh [u q] a))\n"
  "      |.((sew o [p q b] a))\n"
  "      |.((sew u [x q b] a))\n"
  "      |.((swp o a))\n"
  "      |.((swp u a))\n"
  "      |.((xeb a))\n"
  "      |.((pow (end [0 70] a) (r [s %pe] 40)))\n"
  "      |.((sqt a))\n"
  "      |.((mug n))\n"
  "      |.((mug a))\n"
  "      |.((muk syd len yek))\n"
  "      |.((dor k j))\n"
  "      |.((dor a b))\n"
  "      |.((gor k j))\n"
  "      |.((mor k j))\n"
  "      |.((jam n))\n"
  "      |.((cue jim))\n"
  "      |.((cue jum))\n"
  "      |.((cue a))\n"
  "      |.((mat a))\n"
  "      |.((rub x a))\n"
  "      |.((rub 0 q:(mat a)))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* list: the list jets of the second layer, on lists of up to 300 atoms
** and cells, and on nouns that aren't lists: one that ends in an atom
** other than null, an atom alone. The gates are total, or crash on a
** cell, or on one value; the sorts are by a total order, by one that
** isn't, and by one that crashes.
*/
static const c3_c* _list_cor_c[] = {
  "two/find", "two/flop", "two/lent", "two/levy", "two/lien", "two/murn",
  "two/need", "two/reap", "two/reel", "two/roll", "two/skid", "two/skim",
  "two/skip", "two/scag", "two/slag", "two/snag", "two/sort", "two/turn",
  "two/weld", "two/welp", "two/zing",
  0
};

static const c3_c* _list_ops_c[] = {
  "find", "find whole", "flop", "lent", "levy", "levy all",
  "lien", "lien any", "murn", "need", "reap", "reel",
  "roll", "skid", "skim", "skip", "scag", "slag",
  "snag", "sort dor", "sort gor", "sort lth", "turn", "turn crash",
  "weld", "welp", "zing",
  0
};

static const c3_c* _list_off_c[] = {
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "",
  0
};

static const c3_c _list_gen_c[] =
  "=>\n"
  "|%\n"
  "++  lone  |=  s=*  ^-  *  ?:(=(0 (r [s %lc] 3)) (key s) (r [s %la] 12))\n"
  "++  mill\n"
  "  |=  [s=* n=@]  ^-  (list *)\n"
  "  ?:  =(0 n)  ~\n"
  "  (turn (gulf 1 n) |=(i=@ (lone [s i])))\n"
  "++  long\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %lz] 20)\n"
  "  ?:  (lth c 2)  0\n"
  "  ?:  (lth c 17)  (r [s %ln] 30)\n"
  "  (r [s %ln] 300)\n"
  "++  warp\n"
  "  |=  [s=* a=*]  ^-  *\n"
  "  ?@  a  (snag (r [s %wj] 3) `(list *)`~[7 1 [0 0]])\n"
  "  ?:  =(0 (r [s %wd] 4))  [-.a 7]\n"
  "  [-.a $(a +.a, s [s 1])]\n"
  "++  lust  |=  a=*  ^-  (list *)  !<((list *) [-:!>(*(list *)) a])\n"
  "++  nut  |=  a=*  ^-  (unit *)  !<((unit *) [-:!>(*(unit *)) a])\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  k  (r [s %kind] 6)\n"
  "  =/  a0  (mill [s %a] (long [s %a]))\n"
  "  =/  b0  (mill [s %b] (long [s %b]))\n"
  "  =/  a=(list *)  ?:((lth k 4) a0 (lust (warp [s %wa] a0)))\n"
  "  =/  b=(list *)  ?:((lth k 5) b0 (lust (warp [s %wb] b0)))\n"
  "  =/  n  (r [s %n] (add 3 (lent a0)))\n"
  "  =/  c  (r [s %c] 13)\n"
  "  =/  x  (lone [s %x])\n"
  "  =/  ned=(list *)\n"
  "    ?:  =(0 (r [s %nc] 4))  (mill [s %ned] (r [s %nn] 3))\n"
  "    (scag (r [s %nl] 4) (slag n a0))\n"
  "  =/  u=(unit *)  (nut (snag (r [s %u] 5) `(list *)`~[~ [~ x] [~ ~] 7 [1 x]]))\n"
  "  =/  v=(unit *)\n"
  "    ?:  =(0 (r [s %uv] 2))  u\n"
  "    (nut (snag (r [s %v] 4) `(list *)`~[~ [~ x] [~ c] 3]))\n"
  "  :-  [a=a b=b n=n c=c x=x ned=ned u=u v=v]\n"
  "  :~  |.((find ned a))\n"
  "      |.((find a b))\n"
  "      |.((flop a))\n"
  "      |.((lent a))\n"
  "      |.((levy a |=(i=* ?>(?=(@ i) (lth i c)))))\n"
  "      |.((levy a |=(i=* ?=(@ i))))\n"
  "      |.((lien a |=(i=* ?>(?=(@ i) (gte i c)))))\n"
  "      |.((lien a |=(i=* ?=(^ i))))\n"
  "      |.((murn a |=(i=* ?:(?=(^ i) ~ ?:((lth i c) ~ `[i c])))))\n"
  "      |.((need u))\n"
  "      |.((reap n x))\n"
  "      |.((reel a |=([i=* j=*] [i j])))\n"
  "      |.((roll a |=([i=* j=*] [i j])))\n"
  "      |.((skid a |=(i=* ?=(@ i))))\n"
  "      |.((skim a |=(i=* ?>(?=(@ i) (lth i c)))))\n"
  "      |.((skip a |=(i=* ?=(@ i))))\n"
  "      |.((scag n a))\n"
  "      |.((slag n a))\n"
  "      |.((snag n a))\n"
  "      |.((sort a dor))\n"
  "      |.((sort a |=([i=* j=*] (gor i j))))\n"
  "      |.((sort a |=([i=* j=*] ?>(?=(@ i) ?>(?=(@ j) (lth i j))))))\n"
  "      |.((turn a |=(i=* [i c])))\n"
  "      |.((turn a |=(i=* ?<(=(i 7) i))))\n"
  "      |.((weld a b))\n"
  "      |.((welp a b))\n"
  "      |.((zing `(list (list *))`~[a b0 ~ b]))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* float: the arithmetic and comparisons of +rh, +rs, +rd and +rq in each
** rounding mode, and the conversions that reach +fl's own jets, on
** zeros, infinities, NaNs of several payloads, subnormals, the largest
** and smallest numbers, values an ulp or a sign apart, and random ones.
*/
static const c3_c* _float_cor_c[] = {
  "tri/rh", "tri/rs", "tri/rd", "tri/rq", "tri/cofl",
  0
};

static const c3_c* _float_ops_c[] = {
  "add:rh", "sub:rh", "mul:rh", "div:rh", "fma:rh", "sqt:rh",
  "lth:rh", "lte:rh", "equ:rh", "gte:rh", "gth:rh", "drg:rh",
  "grd:rh", "sun:rh", "toi:rh", "add:rs", "sub:rs", "mul:rs",
  "div:rs", "fma:rs", "sqt:rs", "lth:rs", "lte:rs", "equ:rs",
  "gte:rs", "gth:rs", "drg:rs", "grd:rs", "sun:rs", "toi:rs",
  "add:rd", "sub:rd", "mul:rd", "div:rd", "fma:rd", "sqt:rd",
  "lth:rd", "lte:rd", "equ:rd", "gte:rd", "gth:rd", "drg:rd",
  "grd:rd", "sun:rd", "toi:rd", "add:rq", "sub:rq", "mul:rq",
  "div:rq", "fma:rq", "sqt:rq", "lth:rq", "lte:rq", "equ:rq",
  "gte:rq", "gth:rq", "drg:rq", "grd:rq", "sun:rq", "toi:rq",
  0
};

static const c3_c* _float_off_c[] = {
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  0
};

static const c3_c _float_gen_c[] =
  "=>\n"
  "|%\n"
  "++  real\n"
  "  |=  [s=* w=@ p=@ k=@]  ^-  @\n"
  "  =/  c  (r [s %fc] 18)\n"
  "  =/  top  (dec (bex w))\n"
  "  =/  one  (dec (bex (dec w)))\n"
  "  =/  fra  (bits [s %ff] p)\n"
  "  %+  add  (lsh [0 (add w p)] (r [s %fs] 2))\n"
  "  ?:  =(c 0)  0\n"
  "  ?:  =(c 1)  (lsh [0 p] top)\n"
  "  ?:  =(c 2)  (add (lsh [0 p] top) +((r [s %nan] 3)))\n"
  "  ?:  =(c 3)  (add (lsh [0 p] top) (bex (dec p)))\n"
  "  ?:  =(c 4)  (add (lsh [0 p] top) fra)\n"
  "  ?:  &(=(c 5) (lth k 2))  +((r [s %den] 3))\n"
  "  ?:  &(=(c 6) (lth k 2))  fra\n"
  "  ?:  &(=(c 7) |(=(0 k) =(3 k)))  (dec (lsh [0 p] top))\n"
  "  ?:  =(c 8)  (lsh [0 p] one)\n"
  "  ?:  &(=(c 9) (lth k 2))  (lsh [0 p] 1)\n"
  "  ?:  (lth c 14)  (add (lsh [0 p] (add one (r [s %e] 8))) (lsh [0 (sub p 8)] (r [s %f] 256)))\n"
  "  ?:  =(0 k)  (add (lsh [0 p] (r [s %ee] top)) fra)\n"
  "  ?:  =(3 k)  (add (lsh [0 p] +((r [s %ee] (dec top)))) fra)\n"
  "  (add (lsh [0 p] (add (sub one (div top 8)) (r [s %ee] (div top 4)))) fra)\n"
  "++  near\n"
  "  |=  [s=* a=@ w=@ p=@ k=@]  ^-  @\n"
  "  =/  c  (r [s %nc] 8)\n"
  "  ?:  (lth c 2)  a\n"
  "  ?:  =(c 2)  (mix a (bex (add w p)))\n"
  "  ?:  =(c 3)  +(a)\n"
  "  ?:  =(c 4)  ?:(=(0 a) a (dec a))\n"
  "  (real [s %nb] w p k)\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  m=?(%n %u %d %z)  (snag (r [s %m] 4) `(list ?(%n %u %d %z))`~[%n %u %d %z])\n"
  "  ::  XX  +fma gets no subnormal: a sum that rounds to zero has the\n"
  "  ::  exact sum's sign from the jets, and is positive from +fl\n"
  "  ::\n"
  "  =/  k  0\n"
  "  =/  j  0\n"
  "  =/  f  3\n"
  "  =/  ha  (real [s %ha] 5 10 k)\n"
  "  =/  hb  (near [s %hb] ha 5 10 j)\n"
  "  =/  hc  (near [s %hc] hb 5 10 j)\n"
  "  =/  hf  ^-  [@ @ @]\n"
  "    =/  a  (real [s %hf] 5 10 f)\n"
  "    =/  b  (near [s %hg] a 5 10 f)\n"
  "    [a b (near [s %hh] b 5 10 f)]\n"
  "  =/  sa  (real [s %sa] 8 23 k)\n"
  "  =/  sb  (near [s %sb] sa 8 23 j)\n"
  "  =/  sc  (near [s %sc] sb 8 23 j)\n"
  "  =/  sf  ^-  [@ @ @]\n"
  "    =/  a  (real [s %sf] 8 23 f)\n"
  "    =/  b  (near [s %sg] a 8 23 f)\n"
  "    [a b (near [s %sh] b 8 23 f)]\n"
  "  =/  da  (real [s %da] 11 52 k)\n"
  "  =/  db  (near [s %db] da 11 52 j)\n"
  "  =/  dc  (near [s %dc] db 11 52 j)\n"
  "  =/  df  ^-  [@ @ @]\n"
  "    =/  a  (real [s %df] 11 52 f)\n"
  "    =/  b  (near [s %dg] a 11 52 f)\n"
  "    [a b (near [s %dh] b 11 52 f)]\n"
  "  =/  qa  (real [s %qa] 15 112 k)\n"
  "  =/  qb  (near [s %qb] qa 15 112 j)\n"
  "  =/  qc  (near [s %qc] qb 15 112 j)\n"
  "  =/  qf  ^-  [@ @ @]\n"
  "    =/  a  (real [s %qf] 15 112 f)\n"
  "    =/  b  (near [s %qg] a 15 112 f)\n"
  "    [a b (near [s %qh] b 15 112 f)]\n"
  "  =/  u  (big [s %u])\n"
  "  ::  +drg at quad precision takes 13 ms unjetted: one case in ten\n"
  "  ::\n"
  "  =/  slo  =(0 (r [s %slo] 10))\n"
  "  :-  [m=m h=[ha hb hc] s=[sa sb sc] d=[da db dc] q=[qa qb qc] u=u]\n"
  "  :~  |.((~(add rh m) ha hb))\n"
  "      |.((~(sub rh m) ha hb))\n"
  "      |.((~(mul rh m) ha hb))\n"
  "      |.((~(div rh m) ha hb))\n"
  "      |.((~(fma rh m) hf))\n"
  "      |.((~(sqt rh m) ha))\n"
  "      |.((~(lth rh m) ha hb))\n"
  "      |.((~(lte rh m) ha hb))\n"
  "      |.((~(equ rh m) ha hb))\n"
  "      |.((~(gte rh m) ha hb))\n"
  "      |.((~(gth rh m) ha hb))\n"
  "      |.((~(drg rh m) ha))\n"
  "      |.((~(grd rh m) (~(drg rh m) hb)))\n"
  "      |.((~(sun rh m) u))\n"
  "      |.((~(toi rh m) ha))\n"
  "      |.((~(add rs m) sa sb))\n"
  "      |.((~(sub rs m) sa sb))\n"
  "      |.((~(mul rs m) sa sb))\n"
  "      |.((~(div rs m) sa sb))\n"
  "      |.((~(fma rs m) sf))\n"
  "      |.((~(sqt rs m) sa))\n"
  "      |.((~(lth rs m) sa sb))\n"
  "      |.((~(lte rs m) sa sb))\n"
  "      |.((~(equ rs m) sa sb))\n"
  "      |.((~(gte rs m) sa sb))\n"
  "      |.((~(gth rs m) sa sb))\n"
  "      |.((~(drg rs m) sa))\n"
  "      |.((~(grd rs m) (~(drg rs m) sb)))\n"
  "      |.((~(sun rs m) u))\n"
  "      |.((~(toi rs m) sa))\n"
  "      |.((~(add rd m) da db))\n"
  "      |.((~(sub rd m) da db))\n"
  "      |.((~(mul rd m) da db))\n"
  "      |.((~(div rd m) da db))\n"
  "      |.((~(fma rd m) df))\n"
  "      |.((~(sqt rd m) da))\n"
  "      |.((~(lth rd m) da db))\n"
  "      |.((~(lte rd m) da db))\n"
  "      |.((~(equ rd m) da db))\n"
  "      |.((~(gte rd m) da db))\n"
  "      |.((~(gth rd m) da db))\n"
  "      |.((~(drg rd m) da))\n"
  "      |.((~(grd rd m) (~(drg rd m) db)))\n"
  "      |.((~(sun rd m) u))\n"
  "      |.((~(toi rd m) da))\n"
  "      |.((~(add rq m) qa qb))\n"
  "      |.((~(sub rq m) qa qb))\n"
  "      |.((~(mul rq m) qa qb))\n"
  "      |.((~(div rq m) qa qb))\n"
  "      |.((~(fma rq m) qf))\n"
  "      |.((~(sqt rq m) qa))\n"
  "      |.((~(lth rq m) qa qb))\n"
  "      |.((~(lte rq m) qa qb))\n"
  "      |.((~(equ rq m) qa qb))\n"
  "      |.((~(gte rq m) qa qb))\n"
  "      |.((~(gth rq m) qa qb))\n"
  "      |.(?.(slo 0 (~(drg rq m) qa)))\n"
  "      |.(?.(slo 0 (~(grd rq m) (~(drg rq m) qb))))\n"
  "      |.((~(sun rq m) u))\n"
  "      |.((~(toi rq m) qa))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* text: atoms printed and parsed in the auras that have jets (and two
** that don't, where the jets must punt), the phonetic syllables, lines,
** the longest common subsequence, base16, crc32 and JSON: each parser on
** what its printer wrote, on that with a byte changed, and on text of
** quotes, escapes, control bytes and bytes that aren't UTF-8.
*/
static const c3_c* _text_cor_c[] = {
  "qua/scot", "qua/scow", "qua/slaw", "qua/trip", "qua/po", "hex/leer",
  "hex/lune", "hex/loss", "hex/mimes/base16", "hex/checksum/crc", "hex/json",
  0
};

static const c3_c* _text_ops_c[] = {
  "scot %ud", "scot %ux", "scot %uv", "scot %uw", "scot %tas", "scot %p",
  "scot %da", "scow %ud", "scow %ux", "scow %uv", "scow %uw", "scow %tas",
  "scow %p", "slaw %ud", "slaw %ud bent", "slaw %da", "slaw %da bent", "slaw %p",
  "slaw %p bent", "slaw %tas", "slaw %tas bent", "slaw %ux", "slaw %ud text", "trip",
  "trip atom", "ind:po", "ins:po", "tod:po", "tos:po", "to-wain",
  "of-wain", "lune", "lune no end", "loss", "en:base16", "de:base16",
  "de:base16 bent", "crc32", "crc32 short", "en:json", "de:json", "de:json bent",
  "de:json text",
  0
};

static const c3_c* _text_off_c[] = {
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "",
  0
};

static const c3_c _text_gen_c[] =
  "=>\n"
  "|%\n"
  "++  byte\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %bc] 20)\n"
  "  ?:  (lth c 9)  (add 'a' (r [s %bl] 26))\n"
  "  ?:  (lth c 12)  (add '0' (r [s %bd] 10))\n"
  "  ?:  (lth c 16)\n"
  "    (snag (r [s %bp] 14) `(list @)`~[10 13 9 ' ' '\"' '\\\\' '/' '-' '.' '~' ',' ':' '{' '['])\n"
  "  ?:  (lth c 18)  (r [s %bx] 32)\n"
  "  (add 128 (r [s %bh] 128))\n"
  "++  text\n"
  "  |=  s=*  ^-  @t\n"
  "  =/  n  (r [s %tn] 40)\n"
  "  ?:  =(0 n)  ''\n"
  "  (rap 3 (turn (gulf 1 n) |=(i=@ (byte [s i]))))\n"
  "++  bent\n"
  "  |=  [s=* a=@]  ^-  @t\n"
  "  =/  n  (met 3 a)\n"
  "  ?:  =(0 n)  (byte s)\n"
  "  (sew 3 [(r [s %bi] n) 1 (byte [s %bb])] a)\n"
  "++  word\n"
  "  |=  s=*  ^-  @tas\n"
  "  (rap 3 (turn (gulf 1 +((r [s %wn] 12))) |=(i=@ (add 'a' (r [s i %wl] 26)))))\n"
  "++  nums  `(list @ta)`~['0' '1' '-1' '12.5' '1e10' '-0.25E-3' '123456789012345678901234567890']\n"
  "++  jval\n"
  "  |=  [s=* d=@]  ^-  json\n"
  "  =/  c  (r [s %jc] ?:(=(0 d) 5 8))\n"
  "  ?:  =(c 0)  ~\n"
  "  ?:  =(c 1)  [%b =(0 (r [s %jb] 2))]\n"
  "  ?:  =(c 2)  [%n (snag (r [s %jn] (lent nums)) nums)]\n"
  "  ?:  (lth c 5)  [%s (text [s %js])]\n"
  "  ?:  (lth c 7)\n"
  "    [%a (turn (gulf 1 +((r [s %ja] 3))) |=(i=@ ^$(s [s i], d (dec d))))]\n"
  "  :-  %o\n"
  "  %-  ~(gas by *(map @t json))\n"
  "  (turn (gulf 1 +((r [s %jo] 3))) |=(i=@ [(text [s i %k]) ^$(s [s i], d (dec d))]))\n"
  "++  nine\n"
  "  |=  s=*  ^-  (list @)\n"
  "  =/  n  (r [s %nn] 14)\n"
  "  ?:  =(0 n)  ~\n"
  "  (turn (gulf 1 n) |=(i=@ (r [s i %ni] 5)))\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  a  (big [s %a])\n"
  "  =/  w  (end [0 128] a)\n"
  "  =/  x  (r [s %x] 300)\n"
  "  =/  t  (text [s %t])\n"
  "  =/  v  (word [s %v])\n"
  "  =/  j  (jval [s %j] 3)\n"
  "  =/  jt  (en:json:html j)\n"
  "  =/  n  (r [s %n] 40)\n"
  "  =/  hx  (en:base16:mimes:html [n a])\n"
  "  =/  sy=@\n"
  "    =/  c  (r [s %sy] 4)\n"
  "    ?:  =(0 c)  (tos:po (r [s %so] 256))\n"
  "    ?:  =(1 c)  (tod:po (r [s %so] 256))\n"
  "    ?:  =(2 c)  (end [3 3] t)\n"
  "    (bent [s %sb] (tos:po (r [s %so] 256)))\n"
  "  ::  XX  of text that ends in a newline, +to-wain's last line is the\n"
  "  ::  empty one after it, and its jet's the one before. until they\n"
  "  ::  agree, no such text\n"
  "  ::\n"
  "  =/  tw=@t  ?.(&(!=(0 t) =(10 (rsh [3 (dec (met 3 t))] t))) t (cat 3 t 'a'))\n"
  "  =/  l  (nine [s %l])\n"
  "  =/  k  ?:(=(0 (r [s %lk] 3)) (flop l) (nine [s %k]))\n"
  "  :-  [a=a x=x t=t v=v j=j n=n sy=sy l=l k=k]\n"
  "  :~  |.((scot %ud a))\n"
  "      |.((scot %ux a))\n"
  "      |.((scot %uv a))\n"
  "      |.((scot %uw a))\n"
  "      |.((scot %tas v))\n"
  "      |.((scot %p w))\n"
  "      |.((scot %da w))\n"
  "      |.((scow %ud a))\n"
  "      |.((scow %ux a))\n"
  "      |.((scow %uv a))\n"
  "      |.((scow %uw a))\n"
  "      |.((scow %tas v))\n"
  "      |.((scow %p w))\n"
  "      |.((slaw %ud (scot %ud a)))\n"
  "      |.((slaw %ud (bent [s 1] (scot %ud a))))\n"
  "      |.((slaw %da (scot %da w)))\n"
  "      |.((slaw %da (bent [s 2] (scot %da w))))\n"
  "      |.((slaw %p (scot %p w)))\n"
  "      |.((slaw %p (bent [s 3] (scot %p w))))\n"
  "      |.((slaw %tas v))\n"
  "      |.((slaw %tas (bent [s 4] v)))\n"
  "      |.((slaw %ux (scot %ux a)))\n"
  "      |.((slaw %ud t))\n"
  "      |.((trip t))\n"
  "      |.((trip a))\n"
  "      |.((ind:po sy))\n"
  "      |.((ins:po sy))\n"
  "      |.((tod:po x))\n"
  "      |.((tos:po x))\n"
  "      |.((to-wain:format tw))\n"
  "      |.((of-wain:format (to-wain:format tw)))\n"
  "      |.((lune:unix:userlib (cat 3 t 10)))\n"
  "      |.((lune:unix:userlib t))\n"
  "      |.((loss:differ l k))\n"
  "      |.((en:base16:mimes:html [n a]))\n"
  "      |.((de:base16:mimes:html hx))\n"
  "      |.((de:base16:mimes:html (bent [s 5] hx)))\n"
  "      |.((crc32:crc:checksum [(add (met 3 a) (r [s %cn] 3)) a]))\n"
  "      |.((crc32:crc:checksum [n a]))\n"
  "      |.((en:json:html j))\n"
  "      |.((de:json:html jt))\n"
  "      |.((de:json:html (bent [s 6] jt)))\n"
  "      |.((de:json:html t))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* hash: the SHA family, +og's random bits, the Feistel cipher of +ob,
** HMAC, BLAKE2b, Keccak and RIPEMD-160, each against its own formula, on
** data of up to 290 bytes with lengths that are its own, longer (zeros
** follow) or shorter (the data is cut).
*/
static const c3_c* _hash_cor_c[] = {
  "tri/shax", "tri/shay", "tri/shas", "tri/shal", "tri/sha/sha1", "tri/og/raw",
  "tri/ob", "hex/hmac", "hex/blake/blake2b", "hex/kecc", "hex/ripemd",
  0
};

static const c3_c* _hash_ops_c[] = {
  "shax", "shay", "shas", "shal", "sha-1", "raw:og",
  "fein:ob", "fynd:ob", "fynd of fein", "hmac sha-1", "hmac sha-256", "hmac sha-512",
  "blake2b", "keccak-224", "keccak-256", "keccak-384", "keccak-512", "ripemd-160",
  0
};

static const c3_c* _hash_off_c[] = {
  "tri/shax", "tri/shay", "tri/shas", "tri/shal", "tri/sha/sha1", "tri/og/raw",
  "tri/ob/fein", "tri/ob/fynd", "tri/ob", "hex/hmac", "hex/hmac", "hex/hmac",
  "hex/blake/blake2b", "hex/kecc/k224", "hex/kecc/k256", "hex/kecc/k384", "hex/kecc/k512", "hex/ripemd",
  0
};

static const c3_c _hash_gen_c[] =
  "=>\n"
  "|%\n"
  "++  octs\n"
  "  |=  [s=* a=@]  ^-  [@ @]\n"
  "  =/  n  (met 3 a)\n"
  "  =/  c  (r [s %oc] 6)\n"
  "  ?:  (lth c 3)  [n a]\n"
  "  ?:  =(c 3)  [(add n (r [s %op] 70)) a]\n"
  "  ?:  =(c 4)  [(r [s %os] +(n)) a]\n"
  "  [(r [s %on] 200) a]\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  a  (big [s %a])\n"
  "  =/  b  (big [s %b])\n"
  "  =/  x  (wee [s %x])\n"
  "  =/  n  -:(octs [s %n] a)\n"
  "  =/  oa  (octs [s %oa] a)\n"
  "  =/  ok  (octs [s %ok] (end [3 64] b))\n"
  "  =/  w  (r [s %w] 66)\n"
  "  =/  e=@\n"
  "    =/  c  (r [s %ec] 6)\n"
  "    ?:  =(c 0)  (r [s %e] 0x1.0100)\n"
  "    ?:  =(c 1)  (add 0xffff.ff00 (r [s %e] 0x200))\n"
  "    ?:  =(c 2)  (end [0 32] a)\n"
  "    ?:  =(c 3)  (end [0 64] a)\n"
  "    ?:  =(c 4)  (add 0xffff.ffff.ffff.ff00 (r [s %e] 0x200))\n"
  "    a\n"
  "  ::  XX  +blake2b's arm goes wrong on a message or a key that begins\n"
  "  ::  with eight or more zero bytes (the jet agrees with the reference\n"
  "  ::  implementation there), and the two differ on a key over 64 bytes.\n"
  "  ::  until they agree: data cut to its length, and that length its\n"
  "  ::  own (so that no zero byte leads), and keys to 64\n"
  "  ::\n"
  "  =/  ba  =/(m (end [3 -.oa] +.oa) [(met 3 m) m])\n"
  "  =/  bk  =/(k (end [3 (min 64 -.ok)] +.ok) [(met 3 k) k])\n"
  "  ::  the slowest formulas run in one case of eight\n"
  "  ::\n"
  "  =/  slo  =(0 (r [s %slo] 8))\n"
  "  :-  [a=a b=b x=x n=n oa=oa ok=ok w=w e=e]\n"
  "  :~  |.((shax a))\n"
  "      |.((shay n a))\n"
  "      |.((shas b a))\n"
  "      |.((shal n a))\n"
  "      |.((sha-1l:sha n a))\n"
  "      |.((~(raw og b) x))\n"
  "      |.((fein:ob e))\n"
  "      |.((fynd:ob e))\n"
  "      |.((fynd:ob (fein:ob e)))\n"
  "      |.((hmac-sha1l:hmac:crypto ok oa))\n"
  "      |.((hmac-sha256l:hmac:crypto ok oa))\n"
  "      |.((hmac-sha512l:hmac:crypto ok oa))\n"
  "      |.(?.(slo 0 (blake2b:blake:crypto ba bk w)))\n"
  "      |.(?.(slo 0 (keccak-224:keccak:crypto oa)))\n"
  "      |.(?.(slo 0 (keccak-256:keccak:crypto oa)))\n"
  "      |.(?.(slo 0 (keccak-384:keccak:crypto oa)))\n"
  "      |.(?.(slo 0 (keccak-512:keccak:crypto oa)))\n"
  "      |.(?.(slo 0 (ripemd-160:ripemd:crypto oa)))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* parse: the parser combinators, each in a small rule applied to a nail
** of up to 24 characters: mostly the few the rules look for, some any
** byte.
*/
static const c3_c* _parse_cor_c[] = {
  "qua/bend", "qua/cold", "qua/comp", "qua/cook", "qua/easy", "qua/glue",
  "qua/here", "qua/just", "qua/mask", "qua/shim", "qua/stag", "qua/stew",
  "qua/stir", "qua/pfix", "qua/plug", "qua/pose", "qua/sfix",
  0
};

static const c3_c* _parse_ops_c[] = {
  "just", "mask", "shim", "easy", "cold", "cook",
  "stag", "here", "plug", "plug three", "pose", "pfix",
  "sfix", "glue", "bend", "bend plain", "comp", "star",
  "plus", "stir", "stew", "more", "rust",
  0
};

static const c3_c* _parse_off_c[] = {
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "", "",
  "", "", "", "", "",
  0
};

static const c3_c _parse_gen_c[] =
  "=>\n"
  "|%\n"
  "++  char\n"
  "  |=  s=*  ^-  @\n"
  "  =/  c  (r [s %cc] 12)\n"
  "  ?:  (lth c 9)  (snag (r [s %cp] 9) `(list @)`~['a' 'b' 'c' 'n' ',' '0' '7' ' ' 10])\n"
  "  ?:  (lth c 11)  (add 32 (r [s %cq] 95))\n"
  "  (r [s %cr] 256)\n"
  "++  tape\n"
  "  |=  s=*  ^-  ^tape\n"
  "  =/  n  (r [s %tn] 24)\n"
  "  ?:  =(0 n)  ~\n"
  "  (turn (gulf 1 n) |=(i=@ (char [s i])))\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  tx  (tape [s %t])\n"
  "  =/  tub=nail  [[+((r [s %l] 4)) +((r [s %c] 70))] tx]\n"
  "  =/  let  (shim 'a' 'z')\n"
  "  =/  dit  (cook |=(a=@ (sub a '0')) (shim '0' '9'))\n"
  "  ::  XX  +bend's arm exits when its gate declines (produces null),\n"
  "  ::  whatever the gate, where its jet keeps the first rule's product,\n"
  "  ::  as the arm reads. until they agree: gates that don't decline\n"
  "  ::\n"
  "  :-  tub\n"
  "  :~  |.(((just 'a') tub))\n"
  "      |.(((mask \"ab,\") tub))\n"
  "      |.((let tub))\n"
  "      |.(((easy 7) tub))\n"
  "      |.(((cold 3 (just 'a')) tub))\n"
  "      |.(((cook |=(a=@ [a a]) let) tub))\n"
  "      |.(((stag %x (just 'a')) tub))\n"
  "      |.(((here |=([a=pint b=@] [a b]) let) tub))\n"
  "      |.((;~(plug (just 'a') (just 'b')) tub))\n"
  "      |.((;~(plug let let let) tub))\n"
  "      |.((;~(pose (just 'a') (just 'b')) tub))\n"
  "      |.((;~(pfix (just 'a') let) tub))\n"
  "      |.((;~(sfix let (just ',')) tub))\n"
  "      |.((;~((glue (just ',')) let let) tub))\n"
  "      |.((;~((bend |=([a=@ b=@] ^-((unit [@ @]) [~ u=[b a]]))) let let) tub))\n"
  "      |.((;~((bend) let dit) tub))\n"
  "      |.((;~((comp |=([a=@ b=@] [b a])) let let) tub))\n"
  "      |.(((star let) tub))\n"
  "      |.(((plus (mask \"ab\")) tub))\n"
  "      |.(((stir 0 |=([a=@ b=@] (add a b)) dit) tub))\n"
  "      |.(((stew (stet (limo ~[[['a' 'm'] (cold 1 let)] [['n' 'z'] (cold 2 let)] [',' (just ',')]]))) tub))\n"
  "      |.(((more (just ',') (plus let)) tub))\n"
  "      |.((rust tx (star ;~(pose let (just ',')))))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* past: single cases that once differed, or brought the process down, at
** one width or the other: a map whose root has no children, under a gate
** that doesn't need them; lengths and offsets that wrapped a word, and
** an allocation within a page of the most a word counts; direct atoms of
** 63 bits shifted in 64; lists that don't end in null; text with a byte
** of 0xff, or a null inside. Several fail on both sides, as they
** should.
*/
static const c3_c* _past_cor_c[] = {
  "two/by/all", "two/by/any", "two/rep", "two/sew", "two/lsh", "two/muk",
  "one/peg", "two/clz", "two/rig", "two/met", "two/cat", "two/slag",
  "two/zing", "hex/json/de", "hex/checksum/crc", "qua/slaw",
  0
};

static const c3_c* _past_ops_c[] = {
  "all:by no children", "any:by no children", "rep nothing", "rep wrap 32", "rep wrap 64", "rep too wide",
  "sew wrap 32", "sew wrap 64", "lsh near 4 GB", "muk padding", "muk more padding", "muk long key",
  "peg wide", "peg widest", "clz past 32", "rig up", "met wide", "cat wide",
  "bex near 2^64", "bex of the most", "lsh near 2^64", "slag no end", "zing no end", "de:json 0xff",
  "de:json 0xff spaced", "de:json \\u0000", "de:json \\u0000 key", "crc32 of nothing", "slaw %tas null", "slaw %p null",
  "slaw %da null",
  0
};

static const c3_c* _past_off_c[] = {
  "two/by/all", "two/by/any", "two/rep", "two/rep", "two/rep", "two/rep",
  "two/sew", "two/sew", "two/lsh", "two/muk", "two/muk", "two/muk",
  "one/peg", "one/peg", "two/clz", "two/rig", "two/met", "two/cat",
  "two/met", "two/met", "two/lsh", "two/slag", "two/zing", "hex/json",
  "hex/json", "hex/json", "hex/json", "hex/checksum/crc", "qua/slaw", "qua/slaw",
  "qua/slaw",
  0
};

static const c3_c _past_gen_c[] =
  "=>\n"
  "|%\n"
  "++  cast  |=  a=*  ^-  (tree (pair))  !<((tree (pair)) [-:!>(*(tree (pair))) a])\n"
  "++  lust  |=  a=*  ^-  (list *)  !<((list *) [-:!>(*(list *)) a])\n"
  "++  case\n"
  "  |=  s=@  ^-  [* (list (trap *))]\n"
  "  =/  a  (cast [[1 0] 0])\n"
  "  :-  a\n"
  "  :~  |.((~(all by a) |=(q=* =(1 q))))\n"
  "      |.((~(any by a) |=(q=* =(0 q))))\n"
  "      |.((rep [0 27] ~))\n"
  "      |.((rep [3 (bex 30)] ~[1 2 3 4]))\n"
  "      |.((rep [3 (bex 62)] ~[1 2 3 4]))\n"
  "      |.((rep [10 0x3fff.ffff] ~[1 2 3]))\n"
  "      |.((sew 7 [0xffff.ffff 331 1] 1))\n"
  "      |.((sew 7 [0xffff.ffff.ffff.ffff 331 1] 1))\n"
  "      |.((lsh [7 0x3fff.fc1f] 64.557))\n"
  "      |.((muk 0 4 0))\n"
  "      |.((muk 0 8 1))\n"
  "      |.((muk 0 2 0x1.0000.0000))\n"
  "      |.((peg (bex 62) (bex 62)))\n"
  "      |.((peg 0x3fff.ffff.ffff.ffff 0x3fff.ffff.ffff.ffff))\n"
  "      |.((clz [0 40] (add (bex 100) (bex 35))))\n"
  "      |.((rig [10 (bex 60)] 0))\n"
  "      |.((met 63 (bex 128)))\n"
  "      |.((cat 63 (bex 128) 1))\n"
  "      |.((met 0 (bex (sub (bex 64) 2))))\n"
  "      |.((met 0 (bex (dec (bex 64)))))\n"
  "      |.((met 0 (lsh [1 (sub (bex 63) 2)] 1)))\n"
  "      |.((slag 5 (lust [1 2 7])))\n"
  "      |.((zing `(list (list *))`~[~[1] (lust [2 3 7])]))\n"
  "      |.((de:json:html `@t`0xff))\n"
  "      |.((de:json:html `@t`0x20.ff20))\n"
  "      |.((de:json:html '\"a\\\\u0000b\"'))\n"
  "      |.((de:json:html '{\"\\\\u0000k\\\\u0000\":\"\\\\u0000\"}'))\n"
  "      |.((crc32:crc:checksum [0 1]))\n"
  "      |.((slaw %tas `@t`0x71.0078))\n"
  "      |.((slaw %p `@t`(cat 3 '~zod' 0x71.0000)))\n"
  "      |.((slaw %da `@t`(cat 3 '~2000.1.1' 0x71.0000)))\n"
  "  ==\n"
  "--\n"
  "case\n";

/* _fam_u: the families.
*/
static _fam _fam_u[] = {
  { "tree", 600, 0, _tree_cor_c, _tree_ops_c, _tree_off_c, _tree_gen_c },
  { "math", 600, 0, _math_cor_c, _math_ops_c, _math_off_c, _math_gen_c },
  { "bits", 1000, 0, _bits_cor_c, _bits_ops_c, _bits_off_c, _bits_gen_c },
  { "list", 1000, 0, _list_cor_c, _list_ops_c, _list_off_c, _list_gen_c },
  { "float", 400, 0, _float_cor_c, _float_ops_c, _float_off_c, _float_gen_c },
  { "text", 400, 0, _text_cor_c, _text_ops_c, _text_off_c, _text_gen_c },
  { "hash", 120, 0, _hash_cor_c, _hash_ops_c, _hash_off_c, _hash_gen_c },
  { "parse", 1000, 0, _parse_cor_c, _parse_ops_c, _parse_off_c, _parse_gen_c },
  { "past", 1, 1, _past_cor_c, _past_ops_c, _past_off_c, _past_gen_c },
};

static u3_noun _pil;            //  the ivory pill
static c3_w    _mil_w = 20000;  //  timeout of a run, in milliseconds
static c3_t    _tal_t;          //  print tallies
static c3_t    _swp_t;          //  sweep after every case
static c3_t    _sho_t;          //  show a differing case's operands

/* _JUMPS: the most drivers wrapped at once.
*/
#define _JUMPS  256

static u3j_harm* _jmp_ham_u[_JUMPS];               //  wrapped arm
static u3_noun (*_jmp_fun_f[_JUMPS])(u3_noun);     //  its driver
static c3_o      _jmp_ice_o[_JUMPS];               //  its [ice]
static c3_c      _jmp_nam_c[_JUMPS][64];           //  its path
static c3_d      _jmp_cal_d[_JUMPS];               //  calls
static c3_w      _jmp_len_w;                       //  arms wrapped
static c3_t*     _jmp_off_t;                       //  per operation: off?

/* _jump_00() to _jump_ff(): count a call, and make it.
*/
#define _J(h, l)                                    \
  static u3_noun                                    \
  _jump_##h##l(u3_noun cor)                         \
  {                                                 \
    _jmp_cal_d[0x##h##l]++;                         \
    return _jmp_fun_f[0x##h##l](cor);               \
  }
#define _JR(h)                                          \
  _J(h, 0) _J(h, 1) _J(h, 2) _J(h, 3) _J(h, 4) _J(h, 5) \
  _J(h, 6) _J(h, 7) _J(h, 8) _J(h, 9) _J(h, a) _J(h, b) \
  _J(h, c) _J(h, d) _J(h, e) _J(h, f)
#define _JA                                         \
  _JR(0) _JR(1) _JR(2) _JR(3) _JR(4) _JR(5) _JR(6)  \
  _JR(7) _JR(8) _JR(9) _JR(a) _JR(b) _JR(c) _JR(d)  \
  _JR(e) _JR(f)

_JA

#undef  _J
#define _J(h, l)  _jump_##h##l,

static u3_noun (*_jump_f[_JUMPS])(u3_noun) = { _JA };

#undef _J
#undef _JR
#undef _JA

/* u3m_soft_top(): manage.c's top-level wrapper, for a failure as
**                 u3m_bail() left it: u3m_soft() renders its trace.
*/
u3_noun
u3m_soft_top(c3_w    mil_w,
             c3_w    pad_w,
             u3_funk fun_f,
             u3_noun arg,
             void    (*hom_f)(void));

/* _cue_pill(): the ivory pill.
*/
static u3_noun
_cue_pill(void)
{
  u3_cue_xeno* sil_u = u3s_cue_xeno_init_with(ur_fib27, ur_fib28);
  u3_weak      pil   = u3s_cue_xeno_with(sil_u, u3_Ivory_pill_len,
                                         u3_Ivory_pill);
  u3s_cue_xeno_done(sil_u);

  if ( u3_none == pil ) {
    fprintf(stderr, "jet-diff: cue ivory failed\r\n");
    exit(1);
  }
  return pil;
}

/* _setup(): boot a kernel from the ivory pill.
*/
static void
_setup(void)
{
  c3_c* lom_c = getenv("JET_DIFF_LOOM");
  c3_w  lom_w = lom_c ? (c3_w)atoi(lom_c) : 28;

  //  as the binary runs: no battery hashes
  //
  u3C.wag_h |= u3o_hashless;

  u3m_boot_lite((size_t)1 << lom_w);
  _pil = _cue_pill();

  if ( c3n == u3v_boot_lite(u3k(_pil)) ) {
    fprintf(stderr, "jet-diff: boot failed\r\n");
    exit(1);
  }
}

/* _sweep(): words leaked on the home road, by a counting sweep that
**           frees them. [rot] is held by the caller.
*/
static c3_w
_sweep(u3_noun rot)
{
  c3_h wag_h = u3C.wag_h;

  u3C.wag_h |= u3o_debug_ram;
  u3m_grab(_pil, rot);
  u3C.wag_h = wag_h;

  return u3a_sweep_leaked();
}

/* _jump_wrap(): wrap every driver in [cop_u] and under it; [pax_c] is
**               its path. a driver the dashboard has the runtime test
**               (its [ice] off: each call runs the formula too, and a
**               difference bails %fail) is set not to be, while wrapped:
**               the comparison is made here.
*/
static void
_jump_wrap(u3j_core* cop_u, const c3_c* pax_c)
{
  if ( cop_u->arm_u ) {
    for ( u3j_harm* ham_u = cop_u->arm_u; ham_u->fcs_c; ham_u++ ) {
      c3_w i_w = _jmp_len_w;

      if ( !ham_u->fun_f ) {
        continue;
      }
      if ( _JUMPS == i_w ) {
        fprintf(stderr, "jet-diff: over %u drivers in a family\r\n", _JUMPS);
        exit(1);
      }
      _jmp_ham_u[i_w] = ham_u;
      _jmp_fun_f[i_w] = ham_u->fun_f;
      _jmp_ice_o[i_w] = ham_u->ice;
      _jmp_cal_d[i_w] = 0;
      snprintf(_jmp_nam_c[i_w], sizeof(_jmp_nam_c[i_w]), "%s %s",
               pax_c, ham_u->fcs_c);
      ham_u->fun_f = _jump_f[i_w];
      ham_u->ice   = c3y;
      _jmp_len_w++;
    }
  }

  if ( cop_u->dev_u ) {
    for ( u3j_core* kid_u = cop_u->dev_u; kid_u->cos_c; kid_u++ ) {
      c3_c kid_c[256];

      snprintf(kid_c, sizeof(kid_c), "%s/%s", pax_c, kid_u->cos_c);
      _jump_wrap(kid_u, kid_c);
    }
  }
}

/* _jump_find(): wrap the cores under [dev_u] whose path ends in [pat_c],
**               whole names matched; [pax_c] is the path to [dev_u].
**               produces the number of cores found.
*/
static c3_w
_jump_find(u3j_core* dev_u, const c3_c* pax_c, const c3_c* pat_c)
{
  c3_h fon_h = 0;

  for ( u3j_core* kid_u = dev_u; kid_u->cos_c; kid_u++ ) {
    c3_c   kid_c[256];
    size_t len_i, pat_i = strlen(pat_c);

    snprintf(kid_c, sizeof(kid_c), "%s/%s", pax_c, kid_u->cos_c);
    len_i = strlen(kid_c);

    if (  (len_i > pat_i)
       && ('/' == kid_c[len_i - pat_i - 1])
       && !strcmp(kid_c + (len_i - pat_i), pat_c) )
    {
      _jump_wrap(kid_u, kid_c);
      fon_h++;
    }
    else if ( kid_u->dev_u ) {
      fon_h += _jump_find(kid_u->dev_u, kid_c, pat_c);
    }
  }
  return fon_h;
}

/* _jump_on(): wrap the drivers of [fam_u], with its [ops_h] operations,
**             in the tree of the kernel's own kelvin [kel_h].
*/
static void
_jump_on(_fam* fam_u, c3_h ops_h, c3_h kel_h)
{
  u3j_core* top_u;
  c3_c      kel_c[16];

  snprintf(kel_c, sizeof(kel_c), "k%u", kel_h);

  for ( top_u = u3D.dev_u; top_u->cos_c; top_u++ ) {
    if ( !strcmp(kel_c, top_u->cos_c) ) {
      break;
    }
  }
  if ( !top_u->cos_c || !top_u->dev_u ) {
    fprintf(stderr, "jet-diff: no jets for %s\r\n", kel_c);
    exit(1);
  }

  _jmp_len_w = 0;

  for ( c3_w i_w = 0; fam_u->cor_c[i_w]; i_w++ ) {
    c3_h fon_h = _jump_find(top_u->dev_u, kel_c, fam_u->cor_c[i_w]);

    if ( 1 != fon_h ) {
      fprintf(stderr, "jet-diff: %s: %u cores at %s in %s\r\n",
                      fam_u->nam_c, fon_h, fam_u->cor_c[i_w], kel_c);
      exit(1);
    }
  }

  //  which drivers each operation takes off: those at or under its
  //  core, or all
  //
  _jmp_off_t = c3_calloc((size_t)ops_h * _jmp_len_w);

  for ( c3_w i_w = 0; i_w < ops_h; i_w++ ) {
    const c3_c* off_c = fam_u->off_c[i_w];
    size_t      off_i = strlen(off_c);
    c3_h        fon_h = 0;

    for ( c3_w j_w = 0; j_w < _jmp_len_w; j_w++ ) {
      c3_t off_t = !off_i;

      //  the driver's path is "k137/one/add .2"
      //
      for ( const c3_c* pax_c = _jmp_nam_c[j_w];
            !off_t && (pax_c = strchr(pax_c, '/'));  )
      {
        pax_c++;
        off_t = !strncmp(pax_c, off_c, off_i)
             && (('/' == pax_c[off_i]) || (' ' == pax_c[off_i]));
      }
      _jmp_off_t[((size_t)i_w * _jmp_len_w) + j_w] = off_t;
      fon_h += off_t;
    }

    if ( !fon_h ) {
      fprintf(stderr, "jet-diff: %s: %s takes off no driver at %s\r\n",
                      fam_u->nam_c, fam_u->ops_c[i_w], off_c);
      exit(1);
    }
  }
}

/* _jump_off(): unwrap the drivers.
*/
static void
_jump_off(void)
{
  for ( c3_w i_w = 0; i_w < _jmp_len_w; i_w++ ) {
    _jmp_ham_u[i_w]->fun_f = _jmp_fun_f[i_w];
    _jmp_ham_u[i_w]->ice   = _jmp_ice_o[i_w];
    _jmp_ham_u[i_w]->liv   = c3y;
  }
  _jmp_len_w = 0;
  c3_free(_jmp_off_t);
  _jmp_off_t = 0;
}

/* _jump_live(): set live, or not, the drivers that operation [ops_h]
**               takes off.
*/
static void
_jump_live(c3_h ops_h, c3_o liv_o)
{
  c3_t* off_t = _jmp_off_t + ((size_t)ops_h * _jmp_len_w);

  for ( c3_w i_w = 0; i_w < _jmp_len_w; i_w++ ) {
    if ( off_t[i_w] ) {
      _jmp_ham_u[i_w]->liv = liv_o;
    }
  }
}

/* _now(): microseconds, monotonic.
*/
static c3_d
_now(void)
{
  struct timespec tim_u;

  clock_gettime(CLOCK_MONOTONIC, &tim_u);
  return (c3_d)tim_u.tv_sec * 1000000ULL + (c3_d)tim_u.tv_nsec / 1000;
}

/* _w_kick(): fire trap [tap]. an atom of a megabyte or more comes back
**            as [%big mug length]: the home road needn't hold both
**            runs' products, and each was made on its own road.
*/
static u3_noun
_w_kick(u3_noun tap)
{
  u3_noun pro = u3n_kick_on(tap);

  if ( (c3y == u3a_is_atom(pro)) && (u3r_met(3, pro) >= (1 << 20)) ) {
    u3_noun big = u3nt(c3_s3('b', 'i', 'g'), u3r_mug(pro),
                        u3i_word(u3r_met(3, pro)));

    u3z(pro);
    return big;
  }
  return pro;
}

/* _w_slam(): slam [gat sam].
*/
static u3_noun
_w_slam(u3_noun arg)
{
  u3_noun gat = u3k(u3h(arg));
  u3_noun sam = u3k(u3t(arg));

  u3z(arg);
  return u3n_slam_on(gat, sam);
}

/* _w_wish(): compile and run hoon text.
*/
static u3_noun
_w_wish(u3_noun txt)
{
  return u3v_wish_w(txt);
}

/* _soft(): [fun_f] of [arg] on a road of its own: [0 product], [2 trace]
**          for an exit, or [3 mote trace].
*/
static u3_noun
_soft(u3_funk fun_f, u3_noun arg)
{
  return u3m_soft_top(_mil_w, (1 << 20), fun_f, arg, 0);
}

/* _tape_print(): print tape [tap].
*/
static void
_tape_print(u3_noun tap)
{
  while ( c3y == u3du(tap) ) {
    if ( c3y == u3a_is_cat(u3h(tap)) ) fputc((c3_i)u3h(tap), stderr);
    tap = u3t(tap);
  }
}

/* _tank_print(): print tank [tac] without running Hoon: leaves as text,
**                the parts of roses and palms spaced, anything else raw.
*/
static void
_tank_print(u3_noun tac)
{
  u3_noun hed, sty, kid;

  if ( c3y == u3a_is_atom(tac) ) {
    c3_c* str_c = u3r_string(tac);
    fputs(str_c, stderr);
    c3_free(str_c);
  }
  else if ( c3__leaf == u3h(tac) ) {
    _tape_print(u3t(tac));
  }
  else if (  (c3y == u3r_trel(tac, &hed, &sty, &kid))
          && ((c3__rose == hed) || (c3__palm == hed)) )
  {
    while ( c3y == u3du(kid) ) {
      _tank_print(u3h(kid));
      fputc(' ', stderr);
      kid = u3t(kid);
    }
  }
  else {
    u3m_p("tank", tac);
  }
}

/* _sure(): the product of [fun_f] of [arg] on a road of its own, which
**          must not fail: [wat_c] of [nam_c] names it if it does.
*/
static u3_noun
_sure(const c3_c* nam_c, const c3_c* wat_c, u3_funk fun_f, u3_noun arg)
{
  u3_noun pro, sof = u3m_soft(_mil_w, fun_f, arg);

  if ( 0 != u3h(sof) ) {
    fprintf(stderr, "jet-diff: %s: %s failed:\r\n", nam_c, wat_c);
    u3m_p("  mote", u3h(sof));

    for ( u3_noun tan = u3t(sof); c3y == u3du(tan); tan = u3t(tan) ) {
      fprintf(stderr, "  ");
      _tank_print(u3h(tan));
      fprintf(stderr, "\r\n");
    }
    exit(1);
  }

  pro = u3k(u3t(sof));
  u3z(sof);
  return pro;
}

/* _mote(): the name of a failed run's mote, into [mot_c].
*/
static const c3_c*
_mote(u3_noun sof, c3_c mot_c[8])
{
  if ( 2 == u3h(sof) ) {
    return "%exit";
  }
  else {
    u3_noun mot = u3h(u3t(sof));
    c3_w    i_w = 1;

    mot_c[0] = '%';
    if ( c3y == u3a_is_cat(mot) ) {
      for ( ; (i_w < 7) && mot; i_w++, mot >>= 8 ) {
        mot_c[i_w] = (c3_c)(mot & 0xff);
      }
    }
    mot_c[i_w] = 0;
    return mot_c;
  }
}

/* _judge(): compare the run with jets, [jet], and the formula's, [fol].
**           produces 1 if both returned, the same.
*/
static c3_t
_judge(_fam* fam_u, c3_h sed_h, const c3_c* ops_c, _tal* tal_u,
       u3_noun jet, u3_noun fol)
{
  c3_c         jet_c[8], fol_c[8];
  const c3_c*  wat_c = 0;
  c3_t         sam_t = 0;

  if ( (0 == u3h(jet)) && (0 == u3h(fol)) ) {
    if ( c3y == u3r_sing(u3t(jet), u3t(fol)) ) {
      tal_u->sam_d++;
      sam_t = 1;
    }
    else {
      tal_u->bad_d++;

      if ( _tal_t || (tal_u->bad_d <= 3) ) {
        fprintf(stderr, "jet-diff: %s: seed %u, %s: the jet's product is "
                        "%x, the formula's %x\r\n",
                        fam_u->nam_c, sed_h, ops_c,
                        u3r_mug(u3t(jet)), u3r_mug(u3t(fol)));
      }
    }
  }
  else if ( 0 == u3h(jet) ) {
    if ( 2 == u3h(fol) ) {
      wat_c = "the jet returns where the formula exits";
    }
    else {
      tal_u->non_d++;
    }
  }
  else if ( 0 == u3h(fol) ) {
    if ( 2 == u3h(jet) ) {
      wat_c = "the jet exits where the formula returns";
    }
    else {
      tal_u->bal_d++;
    }
  }
  else if ( 2 != u3h(fol) ) {
    tal_u->non_d++;
  }
  else if ( 2 != u3h(jet) ) {
    tal_u->bal_d++;
  }
  else {
    tal_u->exi_d++;
  }

  if ( wat_c ) {
    tal_u->bad_d++;

    if ( _tal_t || (tal_u->bad_d <= 3) ) {
      fprintf(stderr, "jet-diff: %s: seed %u, %s: %s\r\n",
                      fam_u->nam_c, sed_h, ops_c, wat_c);
    }
  }

  //  what was allowed or not concluded, for the tally's reader
  //
  if ( _tal_t && !wat_c && !sam_t && (0 != u3h(jet) || 0 != u3h(fol))
       && !((2 == u3h(jet)) && (2 == u3h(fol))) )
  {
    fprintf(stderr, "jet-diff: %s: seed %u, %s: the jet %s, the formula "
                    "%s\r\n",
                    fam_u->nam_c, sed_h, ops_c,
                    (0 == u3h(jet)) ? "returns" : _mote(jet, jet_c),
                    (0 == u3h(fol)) ? "returns" : _mote(fol, fol_c));
  }

  return sam_t;
}

/* _wish_lib(): compile and run [gen_c] after _lib_c; [nam_c] names it if
**              that fails.
*/
static u3_noun
_wish_lib(const c3_c* nam_c, const c3_c* gen_c)
{
  size_t  lib_i = strlen(_lib_c);
  size_t  gen_i = strlen(gen_c);
  c3_c*   all_c = c3_malloc(lib_i + gen_i + 1);
  u3_noun pro;

  memcpy(all_c, _lib_c, lib_i);
  memcpy(all_c + lib_i, gen_c, gen_i + 1);
  pro = _sure(nam_c, "compilation", _w_wish, u3i_string(all_c));
  c3_free(all_c);

  return pro;
}

/* _try_show(): print a run's outcome.
*/
static void
_try_show(const c3_c* wat_c, u3_noun sof)
{
  c3_c mot_c[8];

  if ( 0 == u3h(sof) ) {
    fprintf(stderr, "  %s returns ", wat_c);
    u3m_p("", u3t(sof));
  }
  else {
    fprintf(stderr, "  %s: %s\r\n", wat_c, _mote(sof, mot_c));
  }
}

/* _try(): run the traps of the hoon in file [pax_c] with and without
**         the drivers of the core at [off_c], and print the outcomes.
*/
static void
_try(const c3_c* pax_c, const c3_c* off_c, c3_h kel_h)
{
  const c3_c* cor_c[] = { off_c, 0 };
  const c3_c* ops_c[] = { "try", 0 };
  const c3_c* opf_c[] = { "", 0 };
  _fam        fam_u   = { "try", 0, 1, cor_c, ops_c, opf_c, 0 };
  FILE*       fil_u   = fopen(pax_c, "rb");
  c3_c*       gen_c;
  long        len_i;
  u3_noun     lit;
  c3_h        i_h = 0;

  if (  !off_c || !fil_u
     || (0 != fseek(fil_u, 0, SEEK_END))
     || (0 > (len_i = ftell(fil_u)))
     || (0 != fseek(fil_u, 0, SEEK_SET)) )
  {
    fprintf(stderr, "jet-diff: try: no JET_DIFF_OFF, or can't read %s\r\n",
                    pax_c);
    exit(1);
  }
  gen_c = c3_calloc(len_i + 1);
  if ( (size_t)len_i != fread(gen_c, 1, len_i, fil_u) ) {
    fprintf(stderr, "jet-diff: try: can't read %s\r\n", pax_c);
    exit(1);
  }
  fclose(fil_u);

  lit = _wish_lib("try", gen_c);
  c3_free(gen_c);

  _jump_on(&fam_u, 1, kel_h);

  for ( u3_noun tap = lit; c3y == u3du(tap); tap = u3t(tap), i_h++ ) {
    u3_noun jet, fol;

    jet = _soft(_w_kick, u3k(u3h(tap)));
    _jump_live(0, c3n);
    fol = _soft(_w_kick, u3k(u3h(tap)));
    _jump_live(0, c3y);

    fprintf(stderr, "jet-diff: try: trap %u:\r\n", i_h);
    _try_show("the jet", jet);
    _try_show("the formula", fol);
    u3z(jet);
    u3z(fol);
  }

  for ( c3_w j_w = 0; j_w < _jmp_len_w; j_w++ ) {
    fprintf(stderr, "jet-diff: try: %-28s %8" PRIu64 " calls\r\n",
                    _jmp_nam_c[j_w], _jmp_cal_d[j_w]);
  }
  _jump_off();
  u3z(lit);
}

/* _list_fam(): the name of the family that tests the core at [pax_c]
**              ("k137/one/two/by/put"), or 0.
*/
static const c3_c*
_list_fam(const c3_c* pax_c)
{
  for ( c3_w i_w = 0; i_w < sizeof(_fam_u) / sizeof(_fam_u[0]); i_w++ ) {
    _fam* fam_u = &_fam_u[i_w];

    if ( fam_u->fix_t ) {
      continue;
    }
    for ( c3_w j_w = 0; fam_u->cor_c[j_w]; j_w++ ) {
      const c3_c* pat_c = fam_u->cor_c[j_w];
      size_t      pat_i = strlen(pat_c);

      for ( const c3_c* cur_c = pax_c; (cur_c = strchr(cur_c, '/')); ) {
        cur_c++;
        if (  !strncmp(cur_c, pat_c, pat_i)
           && (('/' == cur_c[pat_i]) || (0 == cur_c[pat_i])) )
        {
          return fam_u->nam_c;
        }
      }
    }
  }
  return 0;
}

/* _list(): print the cores under [dev_u] that have drivers, each with
**          the family that tests it; count them into [all_h], and the
**          tested into [hav_h].
*/
static void
_list(u3j_core* dev_u, const c3_c* pax_c, c3_h* all_h, c3_h* hav_h)
{
  for ( u3j_core* kid_u = dev_u; kid_u->cos_c; kid_u++ ) {
    c3_c kid_c[256];

    snprintf(kid_c, sizeof(kid_c), "%s/%s", pax_c, kid_u->cos_c);

    if ( kid_u->arm_u && kid_u->arm_u->fcs_c ) {
      const c3_c* fam_c = _list_fam(kid_c);

      fprintf(stderr, "%-10s %s\r\n", fam_c ? fam_c : "-", kid_c);
      (*all_h)++;
      (*hav_h) += !!fam_c;
    }
    if ( kid_u->dev_u ) {
      _list(kid_u->dev_u, kid_c, all_h, hav_h);
    }
  }
}

/* _test_fam(): test one family, on [num_h] cases from seed [low_h];
**              [ful_t] if they are the family's own. produces 1 if it
**              passed.
*/
static c3_t
_test_fam(_fam* fam_u, c3_h kel_h, c3_h low_h, c3_h num_h, c3_t ful_t)
{
  c3_h    ops_h = 0;
  c3_d    bad_d = 0;
  c3_w    leq_w;
  _tal*   tal_u;
  _tal    sum_u = {0};
  u3_noun gat;

  while ( fam_u->ops_c[ops_h] ) {
    ops_h++;
  }
  tal_u = c3_calloc(ops_h * sizeof(*tal_u));

  gat = _wish_lib(fam_u->nam_c, fam_u->gen_c);

  if ( 0 != (leq_w = _sweep(gat)) ) {
    fprintf(stderr, "jet-diff: %s: %" PRIc3_w " words leaked before it\r\n",
                    fam_u->nam_c, leq_w);
    bad_d++;
  }

  _jump_on(fam_u, ops_h, kel_h);

  for ( c3_h sed_h = low_h; sed_h < low_h + num_h; sed_h++ ) {
    u3_noun cas = _sure(fam_u->nam_c, "the generator",
                        _w_slam, u3nc(u3k(gat), u3i_word(sed_h)));
    u3_noun tap = u3t(cas);
    c3_d    was_d = 0, now_d = 0;
    c3_w    i_w = 0;

    for ( c3_w j_w = 0; j_w < ops_h; j_w++ ) {
      was_d += tal_u[j_w].bad_d;
    }

    for ( ; c3y == u3du(tap); tap = u3t(tap), i_w++ ) {
      u3_noun jet, fol;

      if ( i_w == ops_h ) {
        break;
      }

      //  to find the operation that brings the process down
      //
      if ( getenv("JET_DIFF_OPS") ) {
        fprintf(stderr, "jet-diff: %s: seed %u, %s\r\n",
                        fam_u->nam_c, sed_h, fam_u->ops_c[i_w]);
      }

      {
        c3_d one_d = _now(), two_d;

        jet = _soft(_w_kick, u3k(u3h(tap)));
        two_d = _now();
        _jump_live(i_w, c3n);
        fol = _soft(_w_kick, u3k(u3h(tap)));
        _jump_live(i_w, c3y);

        tal_u[i_w].jet_d += two_d - one_d;
        tal_u[i_w].fol_d += _now() - two_d;
      }

      if ( _judge(fam_u, sed_h, fam_u->ops_c[i_w], &tal_u[i_w], jet, fol) ) {
        u3_noun pro = _w_kick(u3k(u3h(tap)));

        if ( c3n == u3r_sing(pro, u3t(jet)) ) {
          tal_u[i_w].bad_d++;
          fprintf(stderr, "jet-diff: %s: seed %u, %s: the jet's product "
                          "on the home road is %x, on a road of its own "
                          "%x\r\n",
                          fam_u->nam_c, sed_h, fam_u->ops_c[i_w],
                          u3r_mug(pro), u3r_mug(u3t(jet)));
        }
        u3z(pro);
      }

      u3z(jet);
      u3z(fol);
    }

    if ( (i_w != ops_h) || (u3_nul != tap) ) {
      fprintf(stderr, "jet-diff: %s: seed %u: the generator's traps aren't "
                      "the %u operations named\r\n",
                      fam_u->nam_c, sed_h, ops_h);
      exit(1);
    }

    for ( c3_w j_w = 0; j_w < ops_h; j_w++ ) {
      now_d += tal_u[j_w].bad_d;
    }
    if ( _sho_t && (now_d != was_d) ) {
      fprintf(stderr, "jet-diff: %s: seed %u: ", fam_u->nam_c, sed_h);
      u3m_p("operands", u3h(cas));
    }
    u3z(cas);

    if ( getenv("JET_DIFF_ROOM") && !(sed_h % (c3_h)atoi(getenv("JET_DIFF_ROOM"))) ) {
      fprintf(stderr, "jet-diff: %s: seed %u: %" PRIc3_w " words open\r\n",
                      fam_u->nam_c, sed_h, u3a_open(u3R));
    }

    if ( _swp_t && (0 != (leq_w = _sweep(gat))) ) {
      fprintf(stderr, "jet-diff: %s: seed %u: %" PRIc3_w " words leaked\r\n",
                      fam_u->nam_c, sed_h, leq_w);
      bad_d++;
    }
  }

  //  the tally, and the checks that the test tested something
  //
  for ( c3_w i_w = 0; i_w < ops_h; i_w++ ) {
    _tal* t_u = &tal_u[i_w];

    sum_u.sam_d += t_u->sam_d;
    sum_u.exi_d += t_u->exi_d;
    sum_u.bal_d += t_u->bal_d;
    sum_u.non_d += t_u->non_d;
    sum_u.bad_d += t_u->bad_d;

    if ( _tal_t || t_u->bad_d ) {
      fprintf(stderr, "jet-diff: %s: %-20s %6" PRIu64 " the same, %6" PRIu64
                      " exits, %4" PRIu64 " jet bails, %4" PRIu64
                      " formula failures, %4" PRIu64 " differences; %"
                      PRIu64 " ms with jets, %" PRIu64 " without\r\n",
                      fam_u->nam_c, fam_u->ops_c[i_w], t_u->sam_d,
                      t_u->exi_d, t_u->bal_d, t_u->non_d, t_u->bad_d,
                      t_u->jet_d / 1000, t_u->fol_d / 1000);
    }
    if ( ful_t && !fam_u->fix_t && !t_u->sam_d ) {
      fprintf(stderr, "jet-diff: %s: %s never returned from both\r\n",
                      fam_u->nam_c, fam_u->ops_c[i_w]);
      bad_d++;
    }
  }
  bad_d += sum_u.bad_d;

  for ( c3_w i_w = 0; i_w < _jmp_len_w; i_w++ ) {
    if ( _tal_t ) {
      fprintf(stderr, "jet-diff: %s: %-28s %8" PRIu64 " calls\r\n",
                      fam_u->nam_c, _jmp_nam_c[i_w], _jmp_cal_d[i_w]);
    }
    if ( ful_t && !_jmp_cal_d[i_w] ) {
      fprintf(stderr, "jet-diff: %s: the driver %s was never called\r\n",
                      fam_u->nam_c, _jmp_nam_c[i_w]);
      bad_d++;
    }
  }
  _jump_off();

  u3z(gat);

  if ( 0 != (leq_w = _sweep(u3_nul)) ) {
    fprintf(stderr, "jet-diff: %s: %" PRIc3_w " words leaked\r\n", fam_u->nam_c, leq_w);
    bad_d++;
  }

  fprintf(stderr, "jet-diff: %s: %u cases of %u operations: %" PRIu64
                  " the same, %" PRIu64 " exits, %" PRIu64 " jet bails, %"
                  PRIu64 " formula failures, %" PRIu64 " differences\r\n",
                  fam_u->nam_c, num_h, ops_h, sum_u.sam_d, sum_u.exi_d,
                  sum_u.bal_d, sum_u.non_d, sum_u.bad_d);

  c3_free(tal_u);
  return 0 == bad_d;
}

/* The census: which drivers the kernel reaches, found by running it.
**
** From the kernel's root core, every arm of every registered core is
** kicked on its default sample, under a budget of milliseconds; a
** product that is a registered core is explored in turn, and so is
** each core's parent. A core is known by its location in the jet
** registry: one core per location is kept, the first found.
*/
static u3p(u3h_root) _cen_loc_p;    //  location -> core
static u3_noun       _cen_que;      //  cores to explore
static c3_d          _cen_arm_d;    //  arms kicked
static c3_d          _cen_bad_d;    //  ... that failed
static c3_d          _cen_tim_d;    //  ... out of time
static c3_d          _cen_cor_d;
static c3_d          _cen_ret_d;    //  kicks again, with a filler sample    //  ... whose product was a core
static c3_w          _cen_mil_w = 100;
static c3_w          _cen_dep_w = 2;   //  unregistered cores in a row
static u3p(u3h_root) _cen_bat_p;    //  unregistered batteries explored
static c3_d          _cen_unr_d;    //  ... how many

/* _cen_w_arm(): kick formula [fol] of [cor], from [any cor fol]: [~ core]
**               if the product is a registered core, or any cell if
**               [any] is yes; else ~.
*/
static u3_noun
_cen_w_arm(u3_noun arg)
{
  u3_noun any = u3h(arg), cor = u3k(u3h(u3t(arg))), fol = u3k(u3t(u3t(arg)));
  u3_noun pro;
  u3_weak loc;
  c3_l    jax_l;

  pro = u3n_nock_on(cor, fol);

  if ( c3y == u3du(pro) ) {
    if ( c3y == any ) {
      u3z(arg);
      return u3nc(u3_nul, pro);
    }
    if ( u3_none != (loc = u3j_spot(pro, &jax_l)) ) {
      u3z(loc);
      u3z(arg);
      return u3nc(u3_nul, pro);
    }
  }
  u3z(arg);
  u3z(pro);
  return u3_nul;
}

static void _cen_bal_print(u3_noun bal);

/* _cen_push(): queue [cor] (transferred) to explore; [dep_w] is the
**              number of unregistered cores it was found through.
*/
static void
_cen_push(u3_noun cor, c3_w dep_w)
{
  _cen_que = u3nc(u3nc(dep_w, cor), _cen_que);
}

/* _cen_kick(): kick formula [fol] of [cor], and queue its product.
*/
static c3_t
_cen_kick(u3_noun cor, u3_noun fol, c3_w dep_w)
{
  c3_t    don_t = 0;
  c3_o    any_o = __(dep_w < _cen_dep_w);
  u3_noun sof   = u3m_soft_top(_cen_mil_w, (1 << 20), _cen_w_arm,
                               u3nt(any_o, u3k(cor), u3k(fol)), 0);

  _cen_arm_d++;
  if ( 0 != u3h(sof) ) {
    _cen_bad_d++;
    if ( (3 == u3h(sof)) && (c3__alrm == u3h(u3t(sof))) ) {
      _cen_tim_d++;
    }
  }
  else {
    don_t = 1;
    if ( u3_nul != u3t(sof) ) {
      _cen_cor_d++;
      _cen_push(u3k(u3t(u3t(sof))), dep_w + 1);
    }
  }
  u3z(sof);
  return don_t;
}

/* _cen_kick_any(): _cen_kick(), and if it fails in a core with a sample,
**                  again with filler samples: an arm can need more
**                  than the default's shape to build its core (+jab:by
**                  needs a map with a node).
*/
static void
_cen_kick_any(u3_noun cor, u3_noun fol, c3_w dep_w)
{
  if ( _cen_kick(cor, fol, dep_w) || (c3n == u3du(u3t(cor))) ) {
    return;
  }
  {
    u3_noun fil[3] = { 0, u3nc(0, 0), u3nt(u3nc(0, 0), 0, 0) };
    c3_t    don_t  = 0;

    for ( c3_w i_w = 0; i_w < 3; i_w++ ) {
      if ( !don_t ) {
        u3_noun mut = u3i_edit(u3k(cor), 6, u3k(fil[i_w]));

        _cen_ret_d++;
        don_t = _cen_kick(mut, fol, dep_w);
        u3z(mut);
      }
      u3z(fil[i_w]);
    }
  }
}

/* _cen_arms(): kick each arm of [cor] under [bat]. a formula whose
**              head is a cell is taken for a fork: an autocons arm's
**              parts are kicked instead. for [7 b c], b is kicked
**              too: an arm =<($ core) gives its core no other way.
**              in an unregistered core, a battery deeper than 16 forks
**              is taken for data.
*/
static void
_cen_arms(u3_noun cor, u3_noun bat, c3_w dep_w, c3_w hit_w)
{
  if ( (c3n == u3du(bat)) || (hit_w > (dep_w ? 16 : 128)) ) {
    return;
  }
  if ( c3y == u3du(u3h(bat)) ) {
    //  [[1 battery] payload] builds a core (an unhinted |% arm): kick
    //  it whole, and descend too, in case it was a fork after all
    //
    if (  (1 == u3h(u3h(bat)))
       && (c3y == u3du(u3t(u3h(bat)))) )
    {
      _cen_kick_any(cor, bat, dep_w);
    }
    _cen_arms(cor, u3h(bat), dep_w, hit_w + 1);
    _cen_arms(cor, u3t(bat), dep_w, hit_w + 1);
    return;
  }
  _cen_kick_any(cor, bat, dep_w);
  if ( (7 == u3h(bat)) && (c3y == u3du(u3t(bat))) ) {
    _cen_kick_any(cor, u3h(u3t(bat)), dep_w);
  }
}

/* _cen_look(): explore [cor] (transferred), found through [dep_w]
**              unregistered cores. a registered core is explored once
**              per location, an unregistered one once per battery.
*/
static void
_cen_look(u3_noun cor, c3_w dep_w)
{
  c3_l    jax_l;
  u3_weak loc = u3j_spot(cor, &jax_l);
  u3_weak had;

  if ( u3_none == loc ) {
    if ( dep_w > _cen_dep_w ) {
      u3z(cor);
      return;
    }
    if ( u3_none != (had = u3h_get(_cen_bat_p, u3h(cor))) ) {
      u3z(had);
      u3z(cor);
      return;
    }
    u3h_put(_cen_bat_p, u3h(cor), u3_nul);
    _cen_unr_d++;
    _cen_arms(cor, u3h(cor), dep_w, 0);
    u3z(cor);
    return;
  }
  if ( u3_none != (had = u3h_get(_cen_loc_p, loc)) ) {
    u3z(had);
    u3z(loc);
    u3z(cor);
    return;
  }
  u3h_put(_cen_loc_p, loc, u3k(cor));
  if ( getenv("JET_DIFF_CEN_TRACE") ) {
    u3_weak act = u3h_get(u3R->jed.war_p, loc);
    fprintf(stderr, "census: look ");
    if ( u3_none != act ) {
      _cen_bal_print(u3h(u3t(u3t(act))));
      u3z(act);
    }
    fprintf(stderr, "\r\n");
  }

  {
    u3_noun pat = u3h(loc);
    u3_weak par = u3_none;

    if ( c3n == u3h(pat) ) {
      par = u3r_at(u3h(u3t(pat)), cor);
    }
    else if ( c3n == u3h(u3t(pat)) ) {
      par = u3r_at(3, cor);
    }
    if ( u3_none != par ) {
      _cen_push(u3k(par), 0);
    }
  }

  _cen_arms(cor, u3h(cor), 0, 0);
  u3z(loc);
  u3z(cor);
}

/* _cen_seed(): queue the registered cores in [non] to depth [dep_w],
**              not below one.
*/
static void
_cen_seed(u3_noun non, c3_w dep_w)
{
  c3_l    jax_l;
  u3_weak loc;

  if ( c3n == u3du(non) ) {
    return;
  }
  if ( u3_none != (loc = u3j_spot(non, &jax_l)) ) {
    u3z(loc);
    _cen_push(u3k(non), 0);
    return;
  }
  if ( dep_w ) {
    _cen_seed(u3h(non), dep_w - 1);
    _cen_seed(u3t(non), dep_w - 1);
  }
}

/* _cen_make(): a core of battery [bat] with [par] at axis [axe] of it,
**              zeros elsewhere. [axe] is in the payload.
*/
static u3_noun
_cen_make(u3_noun bat, c3_w axe_w, u3_noun par)
{
  u3_noun non = u3k(par);

  while ( axe_w > 3 ) {
    non = ( axe_w & 1 ) ? u3nc(0, non) : u3nc(non, 0);
    axe_w >>= 1;
  }
  return u3nc(u3k(bat), non);
}

/* _cen_new: cores made from the cold state, to explore.
*/
static u3_noun _cen_new;
static c3_w    _cen_mad_w;          //  how many

/* _cen_lol(): from the map [lol], parent location to location, a core
**             for each location not reached whose parent is.
*/
static void
_cen_lol(u3_noun bat, c3_w axe_w, u3_noun lol)
{
  if ( u3_nul == lol ) {
    return;
  }
  {
    u3_noun pel = u3h(u3h(lol)), loc = u3t(u3h(lol));
    u3_weak had = u3h_get(_cen_loc_p, loc);

    if ( u3_none != had ) {
      u3z(had);
    }
    else {
      u3_weak par = u3h_get(_cen_loc_p, pel);

      if ( u3_none != par ) {
        _cen_new = u3nc(_cen_make(bat, axe_w, par), _cen_new);
        u3z(par);
      }
    }
  }
  _cen_lol(bat, axe_w, u3h(u3t(lol)));
  _cen_lol(bat, axe_w, u3t(u3t(lol)));
}

/* _cen_rut(): from the map [rut], payload to location, a root core for
**             each location not reached.
*/
static void
_cen_rut(u3_noun bat, u3_noun rut)
{
  if ( u3_nul == rut ) {
    return;
  }
  {
    u3_weak had = u3h_get(_cen_loc_p, u3t(u3h(rut)));

    if ( u3_none != had ) {
      u3z(had);
    }
    else {
      _cen_new = u3nc(u3nc(u3k(bat), u3k(u3h(u3h(rut)))), _cen_new);
    }
  }
  _cen_rut(bat, u3h(u3t(rut)));
  _cen_rut(bat, u3t(u3t(rut)));
}

/* _cen_cold(): from one cold-state entry [kev], [battery bash reg].
*/
static void
_cen_cold(u3_noun kev)
{
  u3_noun bat = u3h(kev), reg = u3t(u3t(kev));

  _cen_rut(bat, u3h(reg));
  for ( u3_noun pas = u3t(reg); u3_nul != pas; pas = u3t(pas) ) {
    u3_noun axe = u3h(u3h(pas));

    if ( c3y == u3a_is_cat(axe) && (axe > 3) ) {
      _cen_lol(bat, (c3_w)axe, u3t(u3h(pas)));
    }
    else if ( 3 == axe ) {
      _cen_lol(bat, 3, u3t(u3h(pas)));
    }
  }
}

/* _cen_drain(): explore what is queued.
*/
static void
_cen_drain(void)
{
  while ( u3_nul != _cen_que ) {
    u3_noun dep = u3h(u3h(_cen_que)), cor = u3k(u3t(u3h(_cen_que)));
    u3_noun nex = u3k(u3t(_cen_que));

    u3z(_cen_que);
    _cen_que = nex;
    _cen_look(cor, (c3_w)dep);
  }
}

/* _cen_bal_print(): print a warm label: core names, innermost first.
*/
static void
_cen_bal_print(u3_noun bal)
{
  if ( c3y == u3du(bal) ) {
    _cen_bal_print(u3t(bal));
    fputc('/', stderr);
    _tank_print(u3h(bal));
  }
}

/* _cen_jax_t: per driver index, reached; per index, a path.
*/
static c3_t*  _cen_jax_t;
static c3_c** _cen_jax_c;
static c3_t   _cen_all_t;           //  print every location
static c3_w   _cen_drv_w;           //  locations with drivers
static c3_w   _cen_non_w;           //  ... without

/* _cen_mark(): note one explored location [kev], [loc core].
*/
static void
_cen_mark(u3_noun kev)
{
  u3_noun loc = u3h(kev);
  u3_weak act = u3h_get(u3R->jed.war_p, loc);

  if ( u3_none == act ) {
    fprintf(stderr, "census: a location with no activation\r\n");
    return;
  }
  {
    c3_l jax_l = (c3_l)u3h(act);

    if ( jax_l ) {
      _cen_jax_t[jax_l] = 1;
      _cen_drv_w++;
    }
    else {
      _cen_non_w++;
    }
    if ( _cen_all_t ) {
      fprintf(stderr, "census: %-6s ", jax_l ? "driver" : "-");
      _cen_bal_print(u3h(u3t(u3t(act))));
      fprintf(stderr, "\r\n");
    }
  }
  u3z(act);
}

/* _cen_unseen: warm-state locations the exploration didn't reach.
*/
static c3_w _cen_war_w, _cen_wun_w, _cen_wdr_w;

static void
_cen_warm(u3_noun kev)
{
  u3_weak had = u3h_get(_cen_loc_p, u3h(kev));

  _cen_war_w++;
  if ( u3_none != had ) {
    u3z(had);
    return;
  }
  _cen_wun_w++;
  if ( u3h(u3t(kev)) ) {
    _cen_wdr_w++;
    fprintf(stderr, "census: registered, not reached, with a driver: ");
    _cen_bal_print(u3h(u3t(u3t(u3t(kev)))));
    fprintf(stderr, "\r\n");
  }
}

/* _cen_paths(): index the drivers under [dev_u] by jax, with paths.
*/
static void
_cen_paths(u3j_core* dev_u, const c3_c* pax_c)
{
  for ( u3j_core* kid_u = dev_u; kid_u->cos_c; kid_u++ ) {
    c3_c kid_c[256];

    snprintf(kid_c, sizeof(kid_c), "%s/%s", pax_c, kid_u->cos_c);
    _cen_jax_c[kid_u->jax_l] = strdup(kid_c);
    if ( kid_u->dev_u ) {
      _cen_paths(kid_u->dev_u, kid_c);
    }
  }
}

/* _cen_drivers(): report the drivers under [dev_u] never reached.
*/
static void
_cen_drivers(u3j_core* dev_u, c3_h* all_h, c3_h* hav_h)
{
  for ( u3j_core* kid_u = dev_u; kid_u->cos_c; kid_u++ ) {
    if ( kid_u->arm_u && kid_u->arm_u->fcs_c ) {
      (*all_h)++;
      if ( _cen_jax_t[kid_u->jax_l] ) {
        (*hav_h)++;
      }
      else {
        fprintf(stderr, "census: never reached: %s\r\n",
                        _cen_jax_c[kid_u->jax_l]);
      }
    }
    if ( kid_u->dev_u ) {
      _cen_drivers(kid_u->dev_u, all_h, hav_h);
    }
  }
}

/* _census(): run the census at kelvin [kel_h].
*/
static void
_census(c3_h kel_h)
{
  c3_c* env_c;
  c3_d  now_d = _now();
  c3_c  kel_c[16];
  c3_h  all_h = 0, hav_h = 0;

  if ( (env_c = getenv("JET_DIFF_CEN_MIL")) ) _cen_mil_w = (c3_w)atoi(env_c);
  _cen_all_t = !!getenv("JET_DIFF_CEN_ALL");

  if ( (env_c = getenv("JET_DIFF_CEN_DEP")) ) _cen_dep_w = (c3_w)atoi(env_c);
  _cen_loc_p = u3h_new();
  _cen_bat_p = u3h_new();
  _cen_que   = u3_nul;
  _cen_seed(u3A->roc, 12);

  fprintf(stderr, "census: %" PRIc3_w " cores to start from\r\n",
                  (c3_w)u3kb_lent(u3k(_cen_que)));

  _cen_drain();

  //  then cores the kicks registered without producing them: made
  //  from the cold state, each with the parent it was registered under
  //
  while ( 1 ) {
    _cen_new = u3_nul;
    u3h_walk(u3R->jed.cod_p, _cen_cold);
    if ( u3_nul == _cen_new ) {
      break;
    }
    for ( u3_noun i = _cen_new; u3_nul != i; i = u3t(i) ) {
      _cen_mad_w++;
      _cen_push(u3k(u3h(i)), 0);
    }
    u3z(_cen_new);
    _cen_drain();
  }

  fprintf(stderr, "census: %" PRIc3_w " cores made from the cold state\r\n",
                  _cen_mad_w);
  fprintf(stderr, "census: %llu arms kicked in %llu ms: %llu failed, "
                  "%llu of them out of time; %llu produced a cell; "
                  "%llu unregistered cores explored; %llu retries\r\n",
                  (unsigned long long)_cen_arm_d,
                  (unsigned long long)((_now() - now_d) / 1000),
                  (unsigned long long)_cen_bad_d,
                  (unsigned long long)_cen_tim_d,
                  (unsigned long long)_cen_cor_d,
                  (unsigned long long)_cen_unr_d,
                  (unsigned long long)_cen_ret_d);

  _cen_jax_t = c3_calloc(u3D.all_l * sizeof(c3_t));
  _cen_jax_c = c3_calloc(u3D.all_l * sizeof(c3_c*));
  _cen_paths(u3D.dev_u, "");

  u3h_walk(_cen_loc_p, _cen_mark);
  fprintf(stderr, "census: %" PRIc3_w " locations reached, %" PRIc3_w
                  " with drivers, %" PRIc3_w " without\r\n",
                  _cen_drv_w + _cen_non_w, _cen_drv_w, _cen_non_w);

  u3h_walk(u3R->jed.war_p, _cen_warm);
  fprintf(stderr, "census: %" PRIc3_w " locations in the warm state, %"
                  PRIc3_w " not reached, %" PRIc3_w " of those with "
                  "drivers\r\n",
                  _cen_war_w, _cen_wun_w, _cen_wdr_w);

  snprintf(kel_c, sizeof(kel_c), "k%u", kel_h);
  for ( u3j_core* top_u = u3D.dev_u; top_u->cos_c; top_u++ ) {
    if ( !strcmp(kel_c, top_u->cos_c) && top_u->dev_u ) {
      _cen_drivers(top_u->dev_u, &all_h, &hav_h);
    }
  }
  fprintf(stderr, "census: %u of %u cores with drivers at %s reached\r\n",
                  hav_h, all_h, kel_c);
}

/* The fuzzer: every driver the census reached, on its own core with
** the data in it replaced.
**
** A core's location depends on its battery and on its parent, found
** at an axis of its payload, and so on up to a root, whose payload
** counts too. Everything else in the core is data: a gate's sample, a
** door's, anything beside the parent. Those axes are filled from a
** seed, shaped like what the census found there, and each arm with a
** driver is kicked twice, as the families' traps are: with drivers
** live, and with that arm's off. The outcomes are judged as theirs.
**
** Odd cases are loosely shaped: an atom may become a cell, a list or a
** tree, and the wrong shapes reach the drivers' checks. Even cases keep
** the shape, an atom for an atom: a formula mostly exits on a cell
** where it wants an atom, and an arm whose cases are all loose may never
** have both sides return, to be compared.
*/
static c3_d _fuz_rng_d;             //  generator state
static c3_t _fuz_sha_t;             //  this case keeps the shape
static c3_i _fuz_pip_i = -1;        //  in a child: the pipe to its parent
static c3_w _fuz_cap_w;             //  largest atom, in bits
static c3_d _fuz_cal_d;             //  calls of the driver under test
static c3_t _fuz_sed_t;             //  the core is a seed
static u3_noun (*_fuz_fun_f)(u3_noun);

/* _fuz_jump(): count a call of the driver under test, and make it.
*/
static u3_noun
_fuz_jump(u3_noun cor)
{
  _fuz_cal_d++;
  return _fuz_fun_f(cor);
}

/* _fuz_rand(): splitmix64.
*/
static c3_d
_fuz_rand(void)
{
  c3_d z_d = (_fuz_rng_d += 0x9e3779b97f4a7c15ULL);
  z_d = (z_d ^ (z_d >> 30)) * 0xbf58476d1ce4e5b9ULL;
  z_d = (z_d ^ (z_d >> 27)) * 0x94d049bb133111ebULL;
  return z_d ^ (z_d >> 31);
}

/* _fuz_bits(): an atom of [len_w] bits, its top bit set.
*/
static u3_atom
_fuz_bits(c3_w len_w)
{
  if ( !len_w ) {
    return 0;
  }
  {
    c3_w     byt_w = (len_w + 7) >> 3;
    c3_y*    buf_y = c3_malloc(byt_w);
    u3_atom  pro;

    for ( c3_w i_w = 0; i_w < byt_w; i_w++ ) {
      buf_y[i_w] = (c3_y)_fuz_rand();
    }
    if ( len_w & 7 ) {
      buf_y[byt_w - 1] &= (c3_y)((1 << (len_w & 7)) - 1);
    }
    buf_y[byt_w - 1] |= (c3_y)(1 << ((len_w - 1) & 7));
    pro = u3i_bytes(byt_w, buf_y);
    c3_free(buf_y);
    return pro;
  }
}

/* _fuz_atom(): an atom: small, at a word's edges, text, or long.
*/
static u3_atom
_fuz_atom(void)
{
  static const c3_w edg_w[] = { 7, 8, 9, 15, 16, 17, 31, 32, 33, 62, 63,
                                64, 65, 127, 128, 129 };
  c3_d r_d = _fuz_rand() % 16;
  c3_w len_w;

  if ( r_d < 5 ) {
    return (u3_atom)(_fuz_rand() % 17);
  }
  else if ( r_d < 8 ) {
    len_w = edg_w[_fuz_rand() % (sizeof(edg_w) / sizeof(edg_w[0]))];
    if ( len_w > _fuz_cap_w ) len_w = _fuz_cap_w;
    {
      u3_atom pro = _fuz_bits(len_w);

      //  2^n - 1 and 2^n as well as random bits
      //
      switch ( _fuz_rand() % 3 ) {
        case 0: u3z(pro); return u3qc_bex(len_w - (len_w > 0));
        case 1: u3z(pro); return u3ka_dec(u3qc_bex(len_w));
        default: return pro;
      }
    }
  }
  else if ( r_d < 11 ) {
    //  text: letters, a space, a newline, a NUL, a byte over 0x7f
    //
    static const c3_c txt_c[] = "abcxyz09 \n\0\xff.-";
    c3_w  len_w = (c3_w)(_fuz_rand() % 24);
    c3_y* buf_y = c3_malloc(len_w + 1);
    u3_atom pro;

    for ( c3_w i_w = 0; i_w < len_w; i_w++ ) {
      buf_y[i_w] = (c3_y)txt_c[_fuz_rand() % (sizeof(txt_c) - 1)];
    }
    pro = u3i_bytes(len_w, buf_y);
    c3_free(buf_y);
    return pro;
  }
  else {
    len_w = (c3_w)(_fuz_rand() % (_fuz_cap_w + 1));
    return _fuz_bits(len_w);
  }
}

/* _fuz_noun(): a noun to fill an axis that held [tem], to depth [dep_w].
*/
static u3_noun
_fuz_noun(u3_noun tem, c3_w dep_w)
{
  c3_d r_d = _fuz_rand() % 16;

  if ( _fuz_sha_t ) {
    if ( r_d < 2 ) {
      return u3k(tem);
    }
    if ( c3y == u3du(tem) ) {
      return u3nc(_fuz_noun(u3h(tem), dep_w), _fuz_noun(u3t(tem), dep_w));
    }
    return _fuz_atom();
  }

  if ( r_d == 0 ) {
    return u3k(tem);
  }
  if ( c3y == u3du(tem) ) {
    if ( (r_d < 13) && dep_w ) {
      return u3nc(_fuz_noun(u3h(tem), dep_w - 1),
                  _fuz_noun(u3t(tem), dep_w - 1));
    }
    return _fuz_atom();
  }
  //  an atom, often a bunt: ~ that could be a list, a tree, a unit
  //
  if ( (r_d < 6) || !dep_w ) {
    return _fuz_atom();
  }
  else if ( r_d < 11 ) {
    c3_w    len_w = (c3_w)(_fuz_rand() % 9);
    u3_noun lis   = u3_nul;

    while ( len_w-- ) {
      lis = u3nc(_fuz_noun(0, dep_w - 1), lis);
    }
    return lis;
  }
  else if ( r_d < 14 ) {
    //  a tree, [n l r]
    //
    return u3nt(_fuz_noun(0, dep_w - 1),
                _fuz_noun(0, dep_w - 1),
                _fuz_noun(0, dep_w - 1));
  }
  else {
    return u3nc(_fuz_noun(0, dep_w - 1), _fuz_noun(0, dep_w - 1));
  }
}

/* _fuz_near(): a noun near [tem], a seed's value: one atom in it
**              changed, to depth [dep_w], or below that a shape kept.
**              _fuz_leaves() counts the leaves to that depth, and
**              _fuz_near_at() changes leaf [lef_w].
*/
static u3_noun _fuz_near(u3_noun tem, c3_w dep_w);

static c3_w
_fuz_leaves(u3_noun tem, c3_w dep_w)
{
  return ( (c3y == u3du(tem)) && dep_w )
    ? _fuz_leaves(u3h(tem), dep_w - 1) + _fuz_leaves(u3t(tem), dep_w - 1)
    : 1;
}

static u3_noun
_fuz_near_at(u3_noun tem, c3_w dep_w, c3_w* lef_w)
{
  if ( (c3y == u3du(tem)) && dep_w ) {
    c3_w hed_w = _fuz_leaves(u3h(tem), dep_w - 1);

    if ( *lef_w < hed_w ) {
      return u3nc(_fuz_near_at(u3h(tem), dep_w - 1, lef_w), u3k(u3t(tem)));
    }
    *lef_w -= hed_w;
    return u3nc(u3k(u3h(tem)), _fuz_near_at(u3t(tem), dep_w - 1, lef_w));
  }
  return _fuz_near(tem, 0);
}

static u3_noun
_fuz_near(u3_noun tem, c3_w dep_w)
{
  if ( c3y == u3du(tem) ) {
    //  a leaf chosen evenly, or one time in eight the whole of it
    //  refilled in its shape
    //
    if ( !dep_w || !(_fuz_rand() % 8) ) {
      return _fuz_noun(tem, 2);
    }
    {
      c3_w lef_w = (c3_w)(_fuz_rand() % _fuz_leaves(tem, dep_w));
      return _fuz_near_at(tem, dep_w, &lef_w);
    }
  }
  else {
    //  0 and 1, a step either way, a bit flipped, a power of 2 at the
    //  edges of the checks drivers make (2^30, a word, a chub) or one
    //  past it, or any atom
    //
    static const c3_w pow_w[] = { 30, 31, 32, 63, 64 };

    switch ( _fuz_rand() % 8 ) {
      case 0:  return 0;
      case 1:  return 1;
      case 2:  return u3qa_inc(tem);
      case 3:  return ( 0 == tem ) ? 0 : u3qa_dec(tem);
      case 4: {
        c3_w bit_w = (c3_w)(_fuz_rand() % (u3r_met(0, tem) + 1));
        return u3kc_mix(u3k(tem), u3qc_bex(bit_w));
      }
      case 5: {
        u3_atom pow = u3qc_bex(pow_w[_fuz_rand() % (sizeof(pow_w) / sizeof(pow_w[0]))]);
        return ( _fuz_rand() & 1 ) ? u3ka_add(pow, 1) : pow;
      }
      default: return _fuz_atom();
    }
  }
}

/* _fuz_code(): is [non] code: over 32 cells, or a battery the census
**              knows? [_fuz_cells()] counts down from a limit.
*/
static c3_d _fuz_cod_d;             //  axes kept for code
static c3_d _fuz_kon_d;             //  axes kept for tables
static u3_noun _fuz_kon;            //  the tables (see _fuz_free())

static c3_w
_fuz_cells(u3_noun non, c3_w lim_w)
{
  while ( lim_w && (c3y == u3du(non)) ) {
    lim_w = _fuz_cells(u3h(non), lim_w - 1);
    non   = u3t(non);
  }
  return lim_w;
}

static c3_t
_fuz_code(u3_noun non)
{
  u3_weak had;

  if ( c3n == u3du(non) ) {
    return 0;
  }
  //  a sample, a bunt or a pin is small; a battery isn't
  //
  if ( !_fuz_cells(non, 32) ) {
    return 1;
  }
  if ( u3_none != (had = u3h_get(_cen_bat_p, non)) ) {
    u3z(had);
    return 1;
  }
  if ( u3R->jed.cod_p && (u3_none != (had = u3h_get(u3R->jed.cod_p, non))) ) {
    u3z(had);
    return 1;
  }
  return 0;
}

/* _fuz_table(): is [non] one of the tables in [_fuz_kon], or a cell of
**               two of them?
*/
static c3_t
_fuz_table(u3_noun non)
{
  for ( u3_noun i = _fuz_kon; u3_nul != i; i = u3t(i) ) {
    if ( c3y == u3r_sing(non, u3h(i)) ) {
      return 1;
    }
  }
  return (c3y == u3du(non)) && _fuz_table(u3h(non)) && _fuz_table(u3t(non));
}

/* _fuz_free(): the data axes of [cor], at location [loc], as a list,
**              relative to [axe]: the core sits at [axe] of the noun
**              being filled.
*/
static u3_noun
_fuz_free(u3_noun cor, u3_noun loc, u3_atom axe)
{
  u3_noun pat = u3h(loc);
  u3_noun axs = u3_nul;
  c3_w    par_w;
  u3_weak par, pel;

  if ( c3y == u3h(pat) ) {
    if ( c3y == u3h(u3t(pat)) ) {
      return u3_nul;                  //  a root: its payload counts
    }
    par_w = 3;
  }
  else {
    if ( c3n == u3a_is_cat(u3h(u3t(pat))) ) {
      return u3_nul;
    }
    par_w = (c3_w)u3h(u3t(pat));
  }

  //  siblings along the path to the parent, but the battery, and the
  //  batteries of unregistered cores between them: code the formula
  //  may call, which the registry doesn't see. The arm's own sample is
  //  always data: its bunt (say [0 0]) can equal a noun the census
  //  took for a battery
  //
  for ( c3_w a_w = par_w; a_w > 1; a_w >>= 1 ) {
    c3_w    sib_w = a_w ^ 1;
    u3_weak sib;

    if ( 2 == sib_w ) {
      continue;
    }
    sib = u3r_at(sib_w, cor);
    if (  !((1 == axe) && (6 == sib_w))
       && (u3_none != sib)
       && _fuz_code(sib) )
    {
      _fuz_cod_d++;
      continue;
    }
    //  and the tables a core carries for its arms, which no caller
    //  changes: +po's syllables, compiled into its drivers
    //
    if ( (u3_none != sib) && _fuz_table(sib) ) {
      _fuz_kon_d++;
      continue;
    }
    axs = u3nc(u3qc_peg(axe, sib_w), axs);
  }

  //  and the parent's, with its location
  //
  par = u3r_at(par_w, cor);
  pel = u3t(u3t(pat));
  if ( (u3_none != par) && (c3y == u3du(pel)) ) {
    u3_noun sub = _fuz_free(par, pel, u3qc_peg(axe, par_w));
    axs = u3kb_weld(axs, sub);
  }
  u3z(axe);
  return axs;
}

/* _fuz_bytes(): [lim_d] less the bytes of [non] (16 a cell, an atom's
**               own), or 0 if they reach it.
*/
static c3_d
_fuz_bytes(u3_noun non, c3_d lim_d)
{
  while ( c3y == u3du(non) ) {
    if ( lim_d <= 16 ) {
      return 0;
    }
    lim_d = _fuz_bytes(u3h(non), lim_d - 16);
    non   = u3t(non);
  }
  {
    c3_d met_d = u3r_met(3, non);
    return ( met_d >= lim_d ) ? 0 : (lim_d - met_d);
  }
}

/* _fuz_w_nock(): [cor fol]: the product of [fol] on [cor]; one of a
**               megabyte or more as [%big mug length] (an atom's length
**               in bytes, else 0), as _w_kick() does an atom: the home
**               road, which takes it, is smaller than the road that
**               made it.
*/
static u3_noun
_fuz_w_nock(u3_noun arg)
{
  u3_noun pro = u3n_nock_on(u3k(u3h(arg)), u3k(u3t(arg)));

  u3z(arg);
  if ( !_fuz_bytes(pro, 1 << 20) ) {
    u3_noun big = u3nt(c3_s3('b', 'i', 'g'), u3r_mug(pro),
                       (c3y == u3du(pro)) ? 0 : u3i_word(u3r_met(3, pro)));

    u3z(pro);
    return big;
  }
  return pro;
}

/* _fuz_sum: one driver arm's outcomes.
*/
typedef struct {
  c3_d sam_d, exi_d, bal_d, non_d, bad_d, cal_d, cas_d;
  c3_d dif_d, ret_d, jex_d;         //  differences by kind: products,
                                    //  the jet returned, the jet exited
} _fuz_sum;

static c3_d _fuz_bad_d;             //  differences, in all
static c3_w _fuz_arm_w;             //  arms tested
static c3_w _fuz_vac_w;             //  ... never with two equal products
static c3_w _fuz_unc_w;             //  ... whose driver was never called

/* _fuz_seed(): a seed from a path and a case.
*/
static c3_d
_fuz_seed(const c3_c* pax_c, c3_d cas_d)
{
  c3_d h_d = 1469598103934665603ULL;

  for ( ; *pax_c; pax_c++ ) {
    h_d = (h_d ^ (c3_y)*pax_c) * 1099511628211ULL;
  }
  return h_d ^ (cas_d * 0x9e3779b97f4a7c15ULL);
}

/* _fuz_arm(): fuzz arm [axe_w] of [cor], harm [ham_u], for [num_d] cases.
*/
static void
_fuz_arm(const c3_c* pax_c, u3_noun cor, u3_noun axs, c3_w axe_w,
         u3j_harm* ham_u, c3_d num_d, c3_d one_d)
{
  _fuz_sum sum_u;
  c3_o     ice_o = ham_u->ice;
  u3_noun  fol   = u3nt(9, axe_w, u3nc(0, 1));
  c3_c     nam_c[300];

  memset(&sum_u, 0, sizeof(sum_u));
  snprintf(nam_c, sizeof(nam_c), "%s .%" PRIc3_w "%s", pax_c, axe_w,
                                 _fuz_sed_t ? " seeded" : "");

  _fuz_fun_f   = ham_u->fun_f;
  ham_u->fun_f = _fuz_jump;
  ham_u->ice   = c3y;
  _fuz_cap_w   = 256;

  for ( c3_d cas_d = (one_d ? one_d : 1);
        cas_d <= (one_d ? one_d : num_d); cas_d++ )
  {
    u3_noun mut = u3k(cor), jet, nol;
    c3_d    cal_d = _fuz_cal_d;

    _fuz_rng_d = _fuz_seed(nam_c, cas_d);
    _fuz_sha_t = !(cas_d & 1);
    if ( 0 <= _fuz_pip_i ) {
      if ( 8 != write(_fuz_pip_i, &cas_d, 8) ) _exit(3);
    }

    if ( !_fuz_sed_t ) {
      for ( u3_noun i = axs; u3_nul != i; i = u3t(i) ) {
        u3_weak tem = u3r_at(u3h(i), cor);
        mut = u3i_edit(mut, u3h(i),
                       _fuz_noun((u3_none == tem) ? 0 : tem, 4));
      }
    }
    //  from a seed: one case in four as it is, so that both sides
    //  return, the rest with one axis moved near the seed's value
    //
    else if ( (cas_d & 3) && (u3_nul != axs) ) {
      u3_noun i = axs;
      u3_weak tem;

      for ( c3_d k_d = _fuz_rand() % u3qb_lent(axs); k_d; k_d-- ) {
        i = u3t(i);
      }
      tem = u3r_at(u3h(i), cor);
      mut = u3i_edit(mut, u3h(i),
                     _fuz_near((u3_none == tem) ? 0 : tem, 8));
    }

    jet = u3m_soft_top(_mil_w, (1 << 20), _fuz_w_nock,
                       u3nc(u3k(mut), u3k(fol)), 0);
    ham_u->liv = c3n;
    nol = u3m_soft_top(_mil_w, (1 << 20), _fuz_w_nock,
                       u3nc(u3k(mut), u3k(fol)), 0);
    ham_u->liv = c3y;

    sum_u.cas_d++;
    if ( _fuz_cal_d > cal_d ) sum_u.cal_d++;

    {
      c3_t jok_t = (0 == u3h(jet)), fok_t = (0 == u3h(nol));
      const c3_c* wat_c = 0;

      if ( jok_t && fok_t ) {
        if ( c3y == u3r_sing(u3t(jet), u3t(nol)) ) sum_u.sam_d++;
        else { wat_c = "different products"; sum_u.dif_d++; }
      }
      else if ( !fok_t && (2 == u3h(nol)) ) {
        if ( jok_t ) {
          wat_c = "the jet returned where the formula exits";
          sum_u.ret_d++;
        }
        else sum_u.exi_d++;
      }
      else if ( fok_t ) {
        if ( 2 == u3h(jet) ) {
          wat_c = "the jet exited where the formula returns";
          sum_u.jex_d++;
        }
        else sum_u.bal_d++;
      }
      else {
        sum_u.non_d++;
        if ( (3 == u3h(nol)) && (c3__alrm == u3h(u3t(nol)))
           && (_fuz_cap_w > 8) )
        {
          _fuz_cap_w >>= 1;
        }
      }

      if ( wat_c ) {
        sum_u.bad_d++;
        _fuz_bad_d++;
        if ( _sho_t || (sum_u.bad_d <= 2) ) {
          fprintf(stderr, "fuzz: %s case %llu: %s\r\n", nam_c,
                          (unsigned long long)cas_d, wat_c);
          if ( _sho_t ) {
            for ( u3_noun i = axs; u3_nul != i; i = u3t(i) ) {
              u3m_p("  sample", u3r_at(u3h(i), mut));
            }
            if ( 0 == u3h(jet) ) u3m_p("  jet", u3t(jet));
            if ( 0 == u3h(nol) ) u3m_p("  formula", u3t(nol));
          }
        }
      }
    }
    u3z(jet);
    u3z(nol);
    u3z(mut);
  }

  ham_u->fun_f = _fuz_fun_f;
  ham_u->ice   = ice_o;
  u3z(fol);

  _fuz_arm_w++;
  if ( !sum_u.cal_d ) _fuz_unc_w++;
  else if ( !sum_u.sam_d ) _fuz_vac_w++;

  if ( 0 <= _fuz_pip_i ) {
    c3_d end_d[4] = { ~0ULL, sum_u.bad_d, !sum_u.cal_d,
                      sum_u.cal_d && !sum_u.sam_d };
    if ( sizeof(end_d) != write(_fuz_pip_i, end_d, sizeof(end_d)) ) _exit(3);
  }

  if ( _tal_t || sum_u.bad_d || !sum_u.cal_d ) {
    fprintf(stderr, "fuzz: %-60s %4llu same %4llu exit %4llu bail "
                    "%4llu fail %4llu bad (%llu products, %llu returned, "
                    "%llu exited), called in %llu of %llu\r\n",
                    nam_c,
                    (unsigned long long)sum_u.sam_d,
                    (unsigned long long)sum_u.exi_d,
                    (unsigned long long)sum_u.bal_d,
                    (unsigned long long)sum_u.non_d,
                    (unsigned long long)sum_u.bad_d,
                    (unsigned long long)sum_u.dif_d,
                    (unsigned long long)sum_u.ret_d,
                    (unsigned long long)sum_u.jex_d,
                    (unsigned long long)sum_u.cal_d,
                    (unsigned long long)sum_u.cas_d);
  }
}

static c3_w _fuz_cra_w;             //  arms whose driver crashed

#ifdef U3_OS_windows
/* _fuz_fork(): no fork on windows: _fuz_arm() in this process, so a
**              jet that brings it down ends the run.
*/
static void
_fuz_fork(const c3_c* pax_c, u3_noun cor, u3_noun axs, c3_w axe_w,
          u3j_harm* ham_u, c3_d num_d, c3_d one_d)
{
  _fuz_arm(pax_c, cor, axs, axe_w, ham_u, num_d, one_d);
}
#else
/* _fuz_fork(): _fuz_arm() in a child process, so that a jet that
**              brings the process down is reported, with its case, and
**              the rest go on. the lite boot's loom is a private
**              mapping: the child's writes are its own.
*/
static void
_fuz_fork(const c3_c* pax_c, u3_noun cor, u3_noun axs, c3_w axe_w,
          u3j_harm* ham_u, c3_d num_d, c3_d one_d)
{
  c3_i  pip_i[2];
  pid_t pid_i;

  fflush(stderr);
  if ( pipe(pip_i) || (0 > (pid_i = fork())) ) {
    fprintf(stderr, "fuzz: fork: %s\r\n", strerror(errno));
    exit(1);
  }

  if ( 0 == pid_i ) {
    close(pip_i[0]);
    _fuz_pip_i = pip_i[1];
    _fuz_arm(pax_c, cor, axs, axe_w, ham_u, num_d, one_d);
    fflush(stderr);
    _exit(0);
  }

  close(pip_i[1]);
  {
    c3_d  cas_d = 0, val_d, end_d[3];
    c3_t  end_t = 0;
    c3_i  sat_i;

    while ( 8 == read(pip_i[0], &val_d, 8) ) {
      if ( ~0ULL == val_d ) {
        if ( sizeof(end_d) == read(pip_i[0], end_d, sizeof(end_d)) ) {
          end_t = 1;
        }
        break;
      }
      cas_d = val_d;
    }
    close(pip_i[0]);
    waitpid(pid_i, &sat_i, 0);

    _fuz_arm_w++;
    if ( end_t ) {
      _fuz_bad_d += end_d[0];
      _fuz_unc_w += (c3_w)end_d[1];
      _fuz_vac_w += (c3_w)end_d[2];
    }
    else {
      _fuz_cra_w++;
      fprintf(stderr, "fuzz: %s .%" PRIc3_w "%s case %llu: the process died "
                      "(%s %d)\r\n",
                      pax_c, axe_w, _fuz_sed_t ? " seeded" : "",
                      (unsigned long long)cas_d,
                      WIFSIGNALED(sat_i) ? "signal" : "exit",
                      WIFSIGNALED(sat_i) ? WTERMSIG(sat_i) : WEXITSTATUS(sat_i));
    }
  }
}
#endif

/* _fuz_hap(): each arm in the map [hap], axis to harm index, of driver
**             core [cop_u].
*/
static void
_fuz_hap(const c3_c* pax_c, u3_noun cor, u3_noun axs, u3j_core* cop_u,
         u3_noun hap, c3_d num_d, c3_d one_d)
{
  if ( u3_nul == hap ) {
    return;
  }
  {
    u3_noun axe = u3h(u3h(hap)), inx = u3t(u3h(hap));
    u3j_harm* ham_u = &cop_u->arm_u[inx];

    if ( ham_u->fun_f && (c3y == u3a_is_cat(axe)) ) {
      _fuz_fork(pax_c, cor, axs, (c3_w)axe, ham_u, num_d, one_d);
    }
  }
  _fuz_hap(pax_c, cor, axs, cop_u, u3h(u3t(hap)), num_d, one_d);
  _fuz_hap(pax_c, cor, axs, cop_u, u3t(u3t(hap)), num_d, one_d);
}

static c3_d        _fuz_num_d;
static c3_d        _fuz_one_d;
static const c3_c* _fuz_pat_c;

/* _fuz_loc(): fuzz the location [kev], [loc core], if it has a driver.
*/
static void
_fuz_loc(u3_noun kev)
{
  u3_noun loc = u3h(kev), cor = u3t(kev);
  u3_weak act = u3h_get(u3R->jed.war_p, loc);
  c3_l    jax_l;

  if ( u3_none == act ) {
    return;
  }
  jax_l = (c3_l)u3h(act);
  if ( jax_l && u3D.ray_u[jax_l].arm_u
     && (!_fuz_pat_c || strstr(_cen_jax_c[jax_l], _fuz_pat_c)) )
  {
    u3_noun axs = _fuz_free(cor, loc, 1);

    _fuz_hap(_cen_jax_c[jax_l], cor, axs, &u3D.ray_u[jax_l],
             u3h(u3t(act)), _fuz_num_d, _fuz_one_d);
    u3z(axs);
  }
  u3z(act);
}

/* _fuz_sed_c: seeds, Hoon of a core with a sample its formula takes, for
**             each arm whose random samples never pass the formula's
**             checks: an aes siv decryption of what its encryption made,
**             scrypt with a small cost, and +fl's rounding and printing
**             on a number of more than its precision.
*/
static const c3_c* _fuz_sed_c[] = {
  "=/  k  (end [3 32] (shal 64 'key'))  =/  v  ~['header' 'nonce']  "
  "=/  g  ~(de siva:aes:crypto k v)  "
  "g(+< (~(en siva:aes:crypto k v) 'a plaintext of more than two blocks'))",
  "=/  k  (end [3 48] (shal 64 'key'))  =/  v  ~['header' 'nonce']  "
  "=/  g  ~(de sivb:aes:crypto k v)  "
  "g(+< (~(en sivb:aes:crypto k v) 'a plaintext of more than two blocks'))",
  "=/  k  (shal 64 'key')  =/  v  ~['header' 'nonce']  "
  "=/  g  ~(de sivc:aes:crypto k v)  "
  "g(+< (~(en sivc:aes:crypto k v) 'a plaintext of more than two blocks'))",
  "=/  g  hsl:scr:crypto  g(+< ['password' 8 'NaCl' 4 4 1 1 32])",
  "=/  g  hsh:scr:crypto  g(+< ['password' 'NaCl' 4 1 1 32])",
  "=/  g  lug:+:fl  g(+< [%ne [-5 (add (bex 120) 0x1.2345)] |])",
  "=/  g  drg:+:fl  g(+< [--3 (add (bex 112) 0x1.2345)])",
  0
};

/* _fuz_byt_c: the jetted arms of /lib/bytestream, and the arms they
**             call, as mikolajpp/hoon-git has them at 89c2ced532 (its
**             first with the name vere registers, bytestream-v0; else
**             mikolajpp/bytestream's master). The library isn't in the
**             ivory pill, so the census never reaches its drivers; each
**             of _fuz_byt_sed_c is compiled after it.
*/
static const c3_c* _fuz_byt_c =
  "=>  |%\n"
  "+$  bays  $+  bays\n"
  "          $:  pos=@ud\n"
  "              data=octs\n"
  "          ==\n"
  "+$  bits  $+  bits\n"
  "          $:  num=@ud\n"
  "              bit=@ub\n"
  "              =bays\n"
  "          ==\n"
  "--\n"
  "=>  ~%  %bytestream-v0  ..part  ~\n"
  "|%\n"
  "++  exceed-at\n"
  "  |=  [pos=@ud sea=bays]\n"
  "  ^-  ?\n"
  "  (gte pos p.data.sea)\n"
  "++  seek-end\n"
  "  |=  sea=bays\n"
  "  ^-  bays\n"
  "  sea(pos p.data.sea)\n"
  "++  still-byte\n"
  "  |=  sea=bays\n"
  "  ^-  ?\n"
  "  (lte +(pos.sea) p.data.sea)\n"
  "++  still-by\n"
  "  |=  [n=@ud sea=bays]\n"
  "  ^-  ?\n"
  "  (lte (add pos.sea n) p.data.sea)\n"
  "++  skip-by\n"
  "  |=  [n=@ud sea=bays]\n"
  "  ^-  bays\n"
  "  ?>  (lte (add pos.sea n) p.data.sea)\n"
  "  sea(pos (add pos.sea n))\n"
  "++  in-size\n"
  "  |=  sea=bays\n"
  "  ^-  @ud\n"
  "  (sub p.data.sea pos.sea)\n"
  "++  is-empty\n"
  "  |=  sea=bays\n"
  "  (gte pos.sea p.data.sea)\n"
  "++  rip-octs\n"
  "  ~/  %rip-octs\n"
  "  |=  a=octs\n"
  "  ^-  (list @)\n"
  "  ?:  =(p.a 0)\n"
  "    ~\n"
  "  =|  hun=(list @)\n"
  "  =+  i=p.a\n"
  "  |-\n"
  "  ?:  =(i 0)\n"
  "    hun\n"
  "  %=  $\n"
  "    i  (dec i)\n"
  "    hun  :_(hun (cut 3 [(dec i) 1] q.a))\n"
  "  ==\n"
  "++  cat-octs\n"
  "  ~/  %cat-octs\n"
  "  |=  [a=octs b=octs]\n"
  "  :-  (add p.a p.b)\n"
  "  (can 3 ~[a b])\n"
  "++  can-octs\n"
  "  ~/  %can-octs\n"
  "  |=  a=(list octs)\n"
  "  ^-  octs\n"
  "  ?:  =(~ a)  [0 0]\n"
  "  =-  [- (can 3 a)]\n"
  "  %+  reel  a\n"
  "  |=  [=octs size=@ud]\n"
  "  (add size p.octs)\n"
  "++  skip-line\n"
  "  ~/  %skip-line\n"
  "  |=  sea=bays\n"
  "  ^-  bays\n"
  "  =+  i=pos.sea\n"
  "  |-\n"
  "  ?:  (exceed-at i sea)\n"
  "    (seek-end sea)\n"
  "  ?:  =('\\0a' (cut 3 [i 1] q.data.sea))\n"
  "    sea(pos +(i))\n"
  "  $(i +(i))\n"
  "++  find-byte\n"
  "  ~/  %find-byte\n"
  "  |=  [bat=@D sea=bays]\n"
  "  ^-  (unit @ud)\n"
  "  =+  i=pos.sea\n"
  "  |-\n"
  "  ?:  (exceed-at i sea)\n"
  "    ~\n"
  "  ?:  =(bat (cut 3 [i 1] q.data.sea))\n"
  "    (some i)\n"
  "  $(i +(i))\n"
  "++  seek-byte\n"
  "  ~/  %seek-byte\n"
  "  |=  [bat=@D sea=bays]\n"
  "  ^-  [(unit @ud) bays]\n"
  "  =/  idx  (find-byte bat sea)\n"
  "  ?~  idx\n"
  "    [~ sea]\n"
  "  [idx sea(pos u.idx)]\n"
  "++  read-byte\n"
  "  ~/  %read-byte\n"
  "  |=  sea=bays\n"
  "  ^-  [@D bays]\n"
  "  ?>  (still-byte sea)\n"
  "  :_  sea(pos +(pos.sea))\n"
  "  (cut 3 [pos.sea 1] q.data.sea)\n"
  "++  read-octs\n"
  "  ~/  %read-octs\n"
  "  |=  [n=@ud sea=bays]\n"
  "  ^-  [octs bays]\n"
  "  ?>  (still-by n sea)\n"
  "  :_  (skip-by n sea)\n"
  "  [n (cut 3 [pos.sea n] q.data.sea)]\n"
  "++  chunk\n"
  "  ~/  %chunk\n"
  "  |=  [size=@ud sea=bays]\n"
  "  ^-  (list octs)\n"
  "  ?:  =(size 0)\n"
  "    ~\n"
  "  =|  hun=(list octs)\n"
  "  |-\n"
  "  =+  rem=(in-size sea)\n"
  "  ?:  =(0 rem)\n"
  "    (flop hun)\n"
  "  ?:  (lth rem size)\n"
  "    =^  octs  sea  (read-octs rem sea)\n"
  "    (flop [octs hun])\n"
  "  =^  octs  sea  (read-octs size sea)\n"
  "  $(hun [octs hun])\n"
  "++  extract\n"
  "  ~/  %extract\n"
  "  |=  [sea=bays rac=$-(bays [@ud @ud])]\n"
  "  ^-  [(list octs) bays]\n"
  "  =|  dal=(list octs)\n"
  "  |-\n"
  "  ?:  (is-empty sea)\n"
  "    :_  sea\n"
  "    (flop dal)\n"
  "  =/  [sip=@ud len=@ud]\n"
  "    (rac sea)\n"
  "  ?:  &(=(0 sip) =(0 len))\n"
  "    :_  sea\n"
  "    (flop dal)\n"
  "  =.  sea  (skip-by sip sea)\n"
  "  ?.  (gth len 0)\n"
  "    $\n"
  "  =^  data=octs  sea  (read-octs len sea)\n"
  "  $(dal [data dal])\n"
  "++  fuse-extract\n"
  "  ~/  %fuse-extract\n"
  "  |=  [sea=bays rac=$-(bays [@ud @ud])]\n"
  "  ^-  [octs bays]\n"
  "  =|  dal=(list octs)\n"
  "  |-\n"
  "  ?:  (is-empty sea)\n"
  "    :_  sea\n"
  "    (can-octs (flop dal))\n"
  "  =/  [sip=@ud len=@ud]\n"
  "    (rac sea)\n"
  "  ?:  &(=(0 sip) =(0 len))\n"
  "    :_  sea\n"
  "    (can-octs (flop dal))\n"
  "  =.  sea  (skip-by sip sea)\n"
  "  ?.  (gth len 0)\n"
  "    $\n"
  "  =^  data=octs  sea  (read-octs len sea)\n"
  "  $(dal [data dal])\n"
  "++  need-bits\n"
  "  ~/  %need-bits\n"
  "  |=  [n=@ud pea=bits]\n"
  "  ^-  bits\n"
  "  ?:  (gte num.pea n)\n"
  "    pea\n"
  "  =+  nib=(sub n num.pea)\n"
  "  =/  neb=@ud  (div nib 8)\n"
  "  =?  neb  !=(0 (mod nib 8))\n"
  "    +(neb)\n"
  "  |-\n"
  "  ?:  =(neb 0)\n"
  "    pea\n"
  "  =^  bat  bays.pea  (read-byte bays.pea)\n"
  "  %=  $\n"
  "    num.pea  (add num.pea 8)\n"
  "    bit.pea\n"
  "      (add bit.pea (lsh [0 num.pea] bat))\n"
  "    neb  (dec neb)\n"
  "  ==\n"
  "++  drop-bits\n"
  "  ~/  %drop-bits\n"
  "  |=  [n=@ud pea=bits]\n"
  "  ^-  bits\n"
  "  ?:  =(n 0)\n"
  "    pea\n"
  "  %=  pea\n"
  "    bit  (rsh [0 n] bit.pea)\n"
  "    num\n"
  "      ?.  (gth num.pea n)\n"
  "        0\n"
  "      (sub num.pea n)\n"
  "  ==\n"
  "++  peek-bits\n"
  "  ~/  %peek-bits\n"
  "  |=  [n=@ud pea=bits]\n"
  "  ^-  @\n"
  "  ?>  (gte num.pea n)\n"
  "  ?:  =(n 0)\n"
  "    0\n"
  "  %+  dis  bit.pea\n"
  "  (sub (lsh [0 n] 1) 1)\n"
  "++  read-bits\n"
  "  ~/  %read-bits\n"
  "  |=  [n=@ud pea=bits]\n"
  "  ^-  [@ bits]\n"
  "  ?>  (gte num.pea n)\n"
  "  :_  (drop-bits n pea)\n"
  "  %+  dis  bit.pea\n"
  "  (sub (lsh [0 n] 1) 1)\n"
  "++  byte-bits\n"
  "  ~/  %byte-bits\n"
  "  |=  pea=bits\n"
  "  ^-  bits\n"
  "  =+  rem=(dis num.pea 0x7)\n"
  "  ?:  =(rem 0)\n"
  "    pea\n"
  "  %=  pea\n"
  "    num  (sub num.pea rem)\n"
  "    bit  (rsh [0 rem] bit.pea)\n"
  "  ==\n"
  "--\n";

/* _fuz_byt_sed_c: seeds for the bytestream arms, as _fuz_sed_c's.
*/
static const c3_c* _fuz_byt_sed_c[] = {
  "=/  g  rip-octs  g(+< [15 'hel\\00\\00lo world'])",
  "=/  g  cat-octs  g(+< [[7 'hello'] [8 ' w\\00orld']])",
  "=/  g  can-octs  g(+< ~[[7 'hello'] [0 0] [8 ' w\\00orld']])",
  "=/  g  skip-line  g(+< [1 (as-octs:mimes:html 'abc\\0adef\\0agh')])",
  "=/  g  find-byte  g(+< [`@`'o' [5 [15 'hel\\00\\00lo world']]])",
  "=/  g  seek-byte  g(+< [`@`'o' [5 [15 'hel\\00\\00lo world']]])",
  "=/  g  read-byte  g(+< [4 [15 'hel\\00\\00lo world']])",
  "=/  g  read-octs  g(+< [3 [4 [15 'hel\\00\\00lo world']]])",
  "=/  g  chunk  g(+< [4 [1 [15 'hel\\00\\00lo world']]])",
  "=/  r  |=(sea=bays ?:((gte (add pos.sea 3) p.data.sea) [0 0] [1 2]))  "
  "=/  g  extract  g(+< [[0 [15 'hel\\00\\00lo world']] r])",
  "=/  r  |=(sea=bays ?:((gte (add pos.sea 3) p.data.sea) [0 0] [1 2]))  "
  "=/  g  fuse-extract  g(+< [[0 [15 'hel\\00\\00lo world']] r])",
  "=/  g  need-bits  g(+< [17 [10 0b11.0110.1011 [1 (as-octs:mimes:html 'hi')]]])",
  "=/  g  need-bits  g(+< [60 [37 0x1f.ffff.ffff [0 [8 'abcdefgh']]]])",
  "=/  g  drop-bits  g(+< [3 [10 0b11.0110.1011 [1 (as-octs:mimes:html 'hi')]]])",
  "=/  g  peek-bits  g(+< [5 [10 0b11.0110.1011 [1 (as-octs:mimes:html 'hi')]]])",
  "=/  g  read-bits  g(+< [5 [10 0b11.0110.1011 [1 (as-octs:mimes:html 'hi')]]])",
  "=/  g  byte-bits  g(+< [10 0b11.0110.1011 [1 (as-octs:mimes:html 'hi')]])",
  0
};

/* _fuz_sow(): fuzz the arms of the core [hon_c] builds, from it.
*/
static void
_fuz_sow(const c3_c* hon_c)
{
  c3_w    mil_w = _mil_w;
  u3_noun cor;
  u3_weak loc;
  c3_l    jax_l;

  //  compiling takes longer than a case may
  //
  _mil_w = 20000;
  cor    = _sure("fuzz", hon_c, _w_wish, u3i_string(hon_c));
  _mil_w = mil_w;

  if ( u3_none == (loc = u3j_spot(cor, &jax_l)) ) {
    fprintf(stderr, "fuzz: a seed isn't registered: %s\r\n", hon_c);
    _fuz_bad_d++;
    u3z(cor);
  }
  else {
    u3_noun kev = u3nc(loc, cor);

    _fuz_sed_t = 1;
    _fuz_loc(kev);
    _fuz_sed_t = 0;
    u3z(kev);
  }
}

/* _fuzz(): the census, then the fuzzer. produces 1 if no differences.
*/
static c3_t
_fuzz(c3_h kel_h)
{
  c3_c* env_c;

  _fuz_num_d = 100;
  if ( (env_c = getenv("JET_DIFF_FUZ_N")) )    _fuz_num_d = strtoull(env_c, 0, 10);
  if ( (env_c = getenv("JET_DIFF_FUZ_CASE")) ) _fuz_one_d = strtoull(env_c, 0, 10);
  _fuz_pat_c = getenv("JET_DIFF_FUZ_ONLY");

  //  +po's syllable tables, the face sis and dex in its context
  //
  {
    u3_noun tab = _sure("fuzz", "the tables",
                        _w_wish, u3i_string("=>(po [sis dex])"));
    _fuz_kon = u3nl(u3k(u3h(tab)), u3k(u3t(tab)));
    u3z(tab);
  }

  _census(kel_h);
  u3h_walk(_cen_loc_p, _fuz_loc);

  if ( !(env_c = getenv("JET_DIFF_FUZ_SEED")) || strcmp(env_c, "0") ) {
    for ( const c3_c** sed_c = _fuz_sed_c; *sed_c; sed_c++ ) {
      _fuz_sow(*sed_c);
    }
    for ( const c3_c** sed_c = _fuz_byt_sed_c; *sed_c; sed_c++ ) {
      c3_c* hon_c = c3_malloc(strlen(_fuz_byt_c) + strlen(*sed_c) + 1);

      strcpy(hon_c, _fuz_byt_c);
      strcat(hon_c, *sed_c);
      _fuz_sow(hon_c);
      c3_free(hon_c);
    }
  }

  fprintf(stderr, "fuzz: %" PRIc3_w " arms, %llu differences, %" PRIc3_w
                  " crashed; %" PRIc3_w " never called, %" PRIc3_w " never "
                  "with two equal products; %llu axes kept for code, %llu for "
                  "tables\r\n",
                  _fuz_arm_w, (unsigned long long)_fuz_bad_d, _fuz_cra_w,
                  _fuz_unc_w, _fuz_vac_w, (unsigned long long)_fuz_cod_d,
                  (unsigned long long)_fuz_kon_d);
  return (0 == _fuz_bad_d) && (0 == _fuz_cra_w);
}

int
main(int argc, char* argv[])
{
  c3_c*   fam_c = getenv("JET_DIFF_FAM");
  c3_c*   low_c = getenv("JET_DIFF_LO");
  c3_c*   num_c = getenv("JET_DIFF_N");
  c3_c*   env_c;
  c3_h    kel_h, run_h = 0;
  c3_t    pas_t = 1;
  u3_noun kel;

  if ( (env_c = getenv("JET_DIFF_MIL")) )  _mil_w = (c3_w)atoi(env_c);
  _tal_t = !!getenv("JET_DIFF_TALLY");
  _swp_t = !!getenv("JET_DIFF_SWEEP");
  _sho_t = !!getenv("JET_DIFF_SHOW");

  _setup();

  kel = _sure("setup", "hoon-version", _w_wish, u3i_string("hoon-version"));
  if ( c3n == u3a_is_cat(kel) ) {
    fprintf(stderr, "jet-diff: hoon-version isn't a small atom\r\n");
    return 1;
  }
  kel_h = (c3_h)kel;

  if ( getenv("JET_DIFF_LIST") ) {
    c3_c kel_c[16];
    c3_h all_h = 0, hav_h = 0;

    snprintf(kel_c, sizeof(kel_c), "k%u", kel_h);

    for ( u3j_core* top_u = u3D.dev_u; top_u->cos_c; top_u++ ) {
      if ( !strcmp(kel_c, top_u->cos_c) && top_u->dev_u ) {
        _list(top_u->dev_u, kel_c, &all_h, &hav_h);
      }
    }
    fprintf(stderr, "jet-diff: %u of %u cores with drivers are tested\r\n",
                    hav_h, all_h);
    return 0;
  }

  if ( getenv("JET_DIFF_FUZZ") ) {
    if ( (env_c = getenv("JET_DIFF_FUZ_MIL")) ) _mil_w = (c3_w)atoi(env_c);
    else _mil_w = 200;
    return _fuzz(kel_h) ? 0 : 1;
  }

  if ( (env_c = getenv("JET_DIFF_CEN_WISH")) ) {
    u3_noun pro = _sure("wish", env_c, _w_wish, u3i_string(env_c));

    if ( getenv("JET_DIFF_CENSUS") ) {
      _census(kel_h);
      {
        c3_l    jax_l;
        u3_weak loc = u3j_spot(pro, &jax_l);
        u3_weak bat = u3h_get(_cen_bat_p, u3h(pro));
        u3_weak had = (u3_none == loc) ? u3_none : u3h_get(_cen_loc_p, loc);

        fprintf(stderr, "census: wish %s: battery explored %s, location "
                        "reached %s, core in the map the same %s\r\n",
                        env_c, (u3_none == bat) ? "no" : "yes",
                        (u3_none == had) ? "no" : "yes",
                        ((u3_none != had) && (c3y == u3r_sing(had, pro)))
                        ? "yes" : "no");
      }
      return 0;
    }
    c3_l    jax_l;
    u3_weak loc = u3j_spot(pro, &jax_l);

    fprintf(stderr, "census: wish %s: %s, jax %" PRIc3_l "\r\n", env_c,
                    (u3_none == loc) ? "not registered" : "registered", jax_l);
    if ( u3_none != loc ) {
      u3_weak act = u3h_get(u3R->jed.war_p, loc);
      if ( u3_none != act ) {
        _cen_bal_print(u3h(u3t(u3t(act))));
        fprintf(stderr, "\r\n");
      }
    }
    return 0;
  }

  if ( getenv("JET_DIFF_CENSUS") ) {
    _census(kel_h);
    return 0;
  }

  if ( (env_c = getenv("JET_DIFF_TRY")) ) {
    _try(env_c, getenv("JET_DIFF_OFF"), kel_h);
    return 0;
  }

  for ( c3_w i_w = 0; i_w < sizeof(_fam_u) / sizeof(_fam_u[0]); i_w++ ) {
    _fam* fam_u = &_fam_u[i_w];

    if ( fam_c && strcmp(fam_c, fam_u->nam_c) ) {
      continue;
    }
    run_h++;

    if ( !_test_fam(fam_u, kel_h,
                    low_c ? (c3_h)atoi(low_c) : 1,
                    num_c ? (c3_h)atoi(num_c) : fam_u->num_h,
                    !low_c && !num_c) )
    {
      fprintf(stderr, "test jet-diff: %s: failed\r\n", fam_u->nam_c);
      pas_t = 0;
    }
  }

  if ( !run_h ) {
    fprintf(stderr, "jet-diff: no family %s\r\n", fam_c ? fam_c : "");
    return 1;
  }
  if ( !pas_t ) {
    return 1;
  }

  fprintf(stderr, "test jet-diff: ok\r\n");
  return 0;
}
