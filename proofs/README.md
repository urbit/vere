# Jet equivalence in Lean 4

Lean checks **78 jet entry points** against their compiled
Nock formulas. The 67 first-order jets use the runtime and representation
assumptions below. The eleven higher-order jets also require a proof about
the caller’s gate. The count excludes wrappers, aliases and Nock-only
helper proofs.

Start with [`Jets.Entry.flop`](Jets.lean). Given a live core with a proper
list sample and the expected `homo` arm, the modeled `u3wb_flop` returns
the unique result of running the compiled Nock battery. It leaves the
caller’s roots intact and transfers one owned result to the caller. The
proof works for every list length and arbitrary noun elements, including
shared elements.

**72 jets** also have [direct C source checks](#direct-c-source-checks).
They cover all 12 layer A files, all 21 layer B files and all 36
layer C files. Shared headers include `divide.h`, `limbs.h` and `bitwise.h`.
The 72 include four entries in `po.c` and are part of the total above.

**Two exceptions to unrestricted equivalence.** For `ins` and `ind`, the
proofs require an atom below 2^24. [PoSource](Jets/PoSource.lean) also
proves two counterexamples. In `ins_high_byte` on `0x017a6f64` and
`ind_high_byte` on `0x01646f7a`, the C model reads the low three bytes
and finds syllable zero, returning `[0 0]`. The compiled Nock compares
the entire atom and returns `0`. The runtime code is unchanged.

This is a source-level experiment. Lean checks a translation of selected C
functions against concrete Nock formulas. The C translation, the extraction
of the formulas and the runtime contracts are trust boundaries.

| Layer | Jet | Input domain | Main proof obligation |
| --- | --- | --- | --- |
| A | [add, sub, dec](Jets/CarrySource.lean) | Canonical atoms, representable sizes, no underflow | Carry and borrow propagation, suffix copies and exact result ownership |
| A | [mul](Jets/MulSource.lean) | Canonical atoms and sufficient space | Tagged fast path, operand order, high carry and scratch lifetime |
| A | [div, mod](Jets/DivSource.lean) | Canonical atoms, positive divisor and sufficient space | Compare word buffers, retain a small dividend or finalize the requested result and release unused storage |
| A | [lth](../pkg/noun/jets/a/lth.c) | Two atoms | Compare words against a Nock loop that repeatedly decrements both atoms |
| A | [min](../pkg/noun/jets/a/min.c) | Two atoms | Keep the selected operand alive when releasing both inputs, including aliases |
| A | [lte, gte, gth, max](Jets/Comparisons.lean) | Two atoms | Follow calls through the compiled comparison arms and handle ties and aliases |
| B | [flop](../pkg/noun/jets/b/flop.c) | A proper list | Retain each borrowed head and transfer the accumulator into the new cell |
| B | [weld](../pkg/noun/jets/b/weld.c) | A proper left list and any suffix | Fill both fields of each deferred cell once, sharing heads and the original suffix |
| B | [need](Jets/Sequence.lean) | Cell or null | Retain the payload or show that neither side returns a value |
| B | [reap, slag, snag](Jets/Sequence.lean) | Direct count and any noun for reap, proper list for slag and snag | Repeated retention, sharing the dropped suffix, and in-range lookup |
| B | [scag, zing](Jets/Prefixes.lean) | Direct count and list for scag, list of lists for zing | Close a partial prefix with null or an entire shared final row |
| B | [find](Jets/Find.lean) | Two lists, haystack length fitting a word | Restart at overlapping positions and handle exhaustion |
| B, D | [lent, wyt:in, wyt:by](Jets/Measure.lean) | List or tree with count fitting a word | Rule out wraparound before boxing the count |
| C | [dor](../pkg/noun/jets/c/dor.c) | Any two nouns | Compare heads before tails and only unify equal children |
| C | [bex, dvr](Jets/Binary.lean) | Representable exponent or positive divisor | Locate a single set bit or transfer two division products, including a retained remainder |
| C | [pow](Jets/PowSource.lean) | Atom base and direct exponent fitting unsigned long | Prove exponentiation by squaring, retain the base for exponent one and consume the GMP temporary |
| C | [met, xeb](Jets/BitSize.lean) | Atom and supported block size for met | Count successive right shifts and box the result |
| C | [lsh, rsh, end](Jets/Shifts.lean) | Bite and atom | Fill the output slab or reuse a full slice |
| C | [cap, mas, peg](Jets/Axes.lean) | Axes ≥ 2 for cap and mas, positive axes for peg | Relate bit masks to recursion by halving |
| C | [cat, cut](Jets/Slices.lean) | Block size, atoms and slice bounds | Concatenate or clamp a slice without adding offset and width |
| C | [can, rap](Jets/Assembly.lean) | Lists of width/atom pairs or atoms | Measure before filling a slab, preserving every borrowed reference |
| C | [dis, con, mix](Jets/Logic.lean) | Two atoms | Match word loops and high-word copies with bitwise Nock recursion |
| C | [ham, ctz](Jets/Counts.lean), [clz](Jets/Leading.lean) | Atom and a bite for clz | Count bits or scan for the first or last set bit |
| C | [sew](Jets/SewSource.lean), [hew](Jets/HewSource.lean) | Bounded offsets and field widths | Overwrite a range or build a tree of slices |
| C | [rip](Jets/RipSource.lean), [rep](Jets/RepSource.lean) | Supported bite and atom or list of atoms | Split and pack fields across word boundaries |
| C | [swp](Jets/SwapSource.lean), [rev](Jets/RevSource.lean), [rig](Jets/RigSource.lean) | Atoms with representable sizes | Reverse blocks, pad or resize with rounding |
| C | [sqt](Jets/SqrtSource.lean) | Atom fitting the limb layout | Return the floor root and remainder |
| C | [tos, tod, ins, ind](Jets/PoSource.lean) | Byte index or 24-bit syllable | Relate both C tables to compiled lookup and search |
| C | [muk](Jets/MukSource.lean), [mug](Jets/MugSource.lean) | Bounded byte span for muk, arbitrary noun for mug | Check the hash input, retries and result ownership |
| C | [aor](Jets/AorSource.lean), [gor, mor](Jets/HashOrderSource.lean) | Two nouns | Compare byte sequences or resolve hash ties |
| D | [tap:in](../pkg/noun/jets/d/in_tap.c) | Any well-formed tree | Visit right, node, left in the result, accounting for both C argument evaluation orders |
| F | [cell, face, cons, core](Jets/Constructors.lean) | Any pair for the first three, current coil layout for core | Handle void types and constant folding, including two references to one payload |

The two `wyt` names are aliases
in [w.h](../pkg/noun/jets/w.h) and have identical formulas at axes 60
of `in` and 54 of `by`. The Nock proof of `wyt` and the C proof of `add` share the same
evaluation theorem for the compiled addition gate.

Eleven additional implementations have conditional higher-order proofs
covering [levy and lien](Jets/Scan.lean),
[turn, skim, skip and murn](Jets/Transform.lean),
[roll and reel](Jets/Folds.lean), [skid](Jets/Skid.lean), [spin](Jets/Spin.lean)
and [sort](Jets/Sort.lean).
These depend on the supplied gate as described below. Together the proofs
cover all 21 C files in [layer B](../pkg/noun/jets/b).

## Reproduce

With elan installed, run the following in this directory. The project pins
[Lean 4.37.1](https://github.com/leanprover/lean4/releases/tag/v4.37.1)
and uses only the bundled Lean libraries. No Vere build is needed to check
the saved terms.

```sh
lake build
lake env leanchecker Jets Checks
```

The default build treats warnings as errors. [Checks.lean](Checks.lean)
also checks that the public theorems use only Lean’s standard
`propext`, `Classical.choice` and `Quot.sound` axioms. It constructs contexts
satisfying the axis assumptions and exercises a concrete ownership ledger.

Check the saved terms against their sources separately. The C check uses
[pycparser](https://github.com/eliben/pycparser) 2.23 (BSD-3-Clause).
The second command needs a Vere binary and a Git checkout containing the
pinned Urbit revision. It reads the revision with `git show` and leaves
the checkout alone.

```sh
python3 lift.py
python3 batteries.py /path/to/urbit-binary /path/to/urbit-repo
```

Both scripts compare by default. After an intentional source change, use
`--write`, review the generated diff and rebuild. For a Hoon update, first
change `URBIT` in [batteries.py](batteries.py). These terms were checked
with [Vere b1a32152f3](https://github.com/urbit/vere/commit/b1a32152f3b718c5e1d4c5d50304fc2e132e83fd)
and [Urbit e1503d28f5, Hoon 135](https://github.com/urbit/urbit/blob/e1503d28f5d9d0d5622d74eeb96d19e5c1b2ea56/pkg/arvo/sys/hoon.hoon).

## Direct C source checks

The pilot uses Lean as an interpreter for a small C fragment. Each
accepted program has a syntax tree, an executable meaning and a printer.
The same tree must print the exact bytes of the complete C file and
satisfy the Nock and ownership theorem. This includes function names,
argument order, both arms of branches, releases, headers and whitespace.

| Files | Functions | Proof |
| --- | --- | --- |
| [lth](../pkg/noun/jets/a/lth.c), [gte](../pkg/noun/jets/a/gte.c) | Worker and core wrapper | [worker_correct and entry_correct](Jets.lean) |
| [lte](../pkg/noun/jets/a/lte.c), [gth](../pkg/noun/jets/a/gth.c), [min](../pkg/noun/jets/a/min.c), [max](../pkg/noun/jets/a/max.c) | Worker, core wrapper and consuming wrapper | [Also consuming_correct](Jets.lean) |
| add, sub, dec | Worker, core and consuming wrappers | [CarrySource](Jets/CarrySource.lean) |
| mul | Worker, core and consuming wrappers | [MulSource](Jets/MulSource.lean) |
| div, mod | Shared helper, workers, core and consuming wrappers | [DivSource](Jets/DivSource.lean) |
| need, lent, reap, slag, snag | Workers and core wrappers, plus consuming lent | [CountedSource](Jets/CountedSource.lean) |
| scag, zing, find | Workers and core wrappers | [NestedSource](Jets/NestedSource.lean) |
| levy, lien, roll, reel | Workers and core wrappers | [GateSource](Jets/GateSource.lean) |
| turn, skim, skip, murn | Workers and core wrappers | [CollectSource](Jets/CollectSource.lean) |
| skid, spin | Borrowing skid and consuming spin with core wrappers | [StateSource](Jets/StateSource.lean) |
| [flop](../pkg/noun/jets/b/flop.c) | Worker, core wrapper and consuming wrapper | [flop_correct, flop_entry_correct and flop_owned_correct](Jets.lean) |
| [weld](../pkg/noun/jets/b/weld.c) | Worker, core wrapper and consuming wrapper | [weld_correct, weld_entry_correct and weld_owned_correct](Jets.lean) |
| [sort](../pkg/noun/jets/b/sort.c) | Recursive partition, list helper, worker and core wrapper | [sort_correct and sort_entry_correct](Jets/SortSource.lean) |
| [cap](../pkg/noun/jets/c/cap.c) | Worker and core wrapper | [cap_correct](Jets/CapSource.lean) |
| bex, mas, peg, met, xeb, dor | Scalar operations and borrowed sample projections | [ScalarSource](Jets/ScalarSource.lean) |
| lsh, rsh, end, cat, cut | Slab offsets and sharing, plus consuming shifts | [ChopSource](Jets/ChopSource.lean) |
| ham, ctz, clz | Word scans and partial high words | [CountSource](Jets/CountSource.lean) |
| can, rap | Size and write passes across a borrowed list | [PackSource](Jets/PackSource.lean) |
| dis, con, mix | Shared word loop, suffix copy and consuming con and mix | [LogicSource](Jets/LogicSource.lean) |
| sew, hew | Slab writes and pending cell fields | [SewSource](Jets/SewSource.lean), [HewSource](Jets/HewSource.lean) |
| rip, rep | Adjacent word loads, split stores and final flush | [RipSource](Jets/RipSource.lean), [RepSource](Jets/RepSource.lean) |
| swp, rev, rig | Reversal, temporary releases and rounding | [SwapSource](Jets/SwapSource.lean), [RevSource](Jets/RevSource.lean), [RigSource](Jets/RigSource.lean) |
| sqt | Scratch allocation and initialized result limbs | [SqrtSource](Jets/SqrtSource.lean) |
| tos, tod, ins, ind | Table entries and optional results | [PoTable](Jets/PoTable.lean), [PoSource](Jets/PoSource.lean) |
| muk, mug | Borrowed and allocated byte buffers, direct digest | [MukSource](Jets/MukSource.lean), [MugSource](Jets/MugSource.lean) |
| aor, gor, mor | Borrowed noun comparisons | [AorSource](Jets/AorSource.lean), [HashOrderSource](Jets/HashOrderSource.lean) |
| dvr | Both output pointers in the shared division helper | [DvrSource](Jets/DvrSource.lean) |
| pow | Fast returns and in-place exponentiation | [PowSource](Jets/PowSource.lean) |

Start with [CompareSource.lean](Jets/CompareSource.lean). For `min`,
the worker compares two signed values, then retains one operand. The
consuming wrapper saves the result before releasing both arguments.
[Fragment.lean](Jets/Fragment.lean) defines local storage, expression
evaluation, short circuiting and statement sequencing. Copying a
handle to a local changes no ownership. Reading an uninitialized
local fails. A comparison uses the signed result of `u3r_comp`.
The concrete programs have no competing unsequenced effects.

[SourceBytes.lean](Jets/SourceBytes.lean) embeds raw file bytes as
lists of natural numbers during elaboration. The kernel checks
`render arm arm.unit = arm.source` by reduction. The source adapter
performs no C parsing. [Render.lean](Jets/Render.lean) specifies the
accepted spelling of the C constructs. A formatting change alone
can break the proof. The checked trees are supplied by hand.

[Refinement.lean](Jets/Refinement.lean) proves that interpreting the
six comparison units gives the same state transformer as the earlier
pycparser lift for every runtime, including failure. This step uses
no runtime laws. An error in the old generator that changes behavior
must now also pass this independent equality proof. The final theorems
use the existing runtime laws to establish successful execution,
the unique Nock value, and the exact remaining ownership inventory.

[CapSource.lean](Jets/CapSource.lean) extends the grammar with a
`c3_w` local and unsigned subtraction. It relates the guarded word
offset and bit read to the earlier value model on live, valid cores.
It uses a bit-length fit hypothesis. The comparison and `cap` proofs
do not assume the same scope for failing executions.

### Arithmetic and GMP

The public theorems in `Jets.Fragment.Arith` are `add_correct`,
`sub_correct`, `mul_correct`, `div_correct`, `mod_correct` and
`dec_correct`. For binary jets, [Verified](Jets/ArithInterface.lean)
packages the worker, core entry and consuming wrapper. Each conclusion
uses `Equivalent`, including a unique Nock value and exact root inventory.
The unary jet has separate entry and ownership theorems. The additional
`u3qa_inc` helper in `dec.c` has a transfer proof conditional on the
`u3i_vint` contract. It is excluded from the jet count.

[CarrySyntax](Jets/CarrySyntax.lean), [MulSyntax](Jets/MulSyntax.lean),
[DivSyntax](Jets/DivSyntax.lean) and [ScratchSyntax](Jets/ScratchSyntax.lean)
check the source spelling including both architecture branches. These
are specialized grammars. They fix control flow and expose selected
operands such as the carry store, free calls and wrapper releases.
The interpreter uses `lg = 5` for 32-bit words and `lg = 6` for 64-bit
words. A word view consists of a number and a remaining length, with
the lowest word at index zero. Slabs and read-only inputs are separate
typed views. Minting is the runtime's consuming atom constructor.

* [Ripple](Jets/Ripple.lean) verifies carry and borrow across both
  word sizes, including the early suffix copy. `room_ok` establishes
  capacity for the sum from the bit count used in `add.c`. The model
  gives the intrinsic and portable implementations the same unsigned
  digit semantics.
* [SingleWord](Jets/SingleWord.lean) proves the 32-bit multiplication
  and division loops, including the bounds on their double-width
  temporaries. The remainder-only loop discards the ghost quotient.
* [Limbs](Jets/Limbs.lean) specifies **GMP as an assumption**. A caller
  supplies `GmpLaws g` for the five mpn calls. The proof establishes
  length, operand order and normalization requirements before using
  these laws. `mpn_mul_1` returns a separate carry. The interpreter
  requires the extra store before minting. [ArithChecks](Jets/ArithChecks.lean)
  uses an executable test double.
* [GmpMemory](Jets/GmpMemory.lean) verifies the packed scratch offsets,
  alignment allowance and odd-word padding. [Divide](Jets/Divide.lean)
  proves the high-to-low comparison, the lengths of both output views
  and the 32-bit conversion bounds. On the 64-bit multi-limb path the
  interpreter fails if the unused slab is left allocated.

The proofs assume valid canonical handles, representable lengths and
successful runtime operations. `Fits` is a conservative sufficient
size bound for multiplication and division. Addition uses a bit-length
bound. The division and subtraction theorems cover positive divisors
and nonnegative differences, and decrement requires a positive atom.
Allocation failures, physical addresses, compiler intrinsics and the
GMP implementation are outside these source-level results.

### Interpreting the list loops

[ListLoop.lean](Jets/ListLoop.lean) evaluates the loop guard, runs the
body in source order and passes the updated locals to the next iteration.
For `u3x_cell(t, &i, &t)` the original value of `t` must be read before
writing either output. Fuel counts guard evaluations. A list of length
`n` takes `n+1`, including the final false guard. The two loop refinement
theorems quantify over every fuel value, including insufficient fuel.

[FlopSource.lean](Jets/FlopSource.lean) proves that the live loop locals
are the remaining input `t` and the owned accumulator `b`. The old value
of `i` is irrelevant because the next iteration writes it first. The
expression interpreter uses `consM` for both C argument orders. The
consuming wrapper saves the result before releasing the input.

[WeldSource.lean](Jets/WeldSource.lean) uses the same loop interpreter
with a [pointer store](Jets/Pointer.lean). The worker begins with `lit`
pointing to the uninitialized `pro`. At each guard, the draft has one
gap and `lit` points exactly to it. A reservation writes two symbolic
addresses to `hed` and `tel`, then the assignment links the still-blank
cell into that gap. The head store checks its address. Copying `tel`
to `lit` preserves the field address after the inner block ends. The
last store can therefore close the draft without access to either
inner pointer variable. See [the sharing invariant](#how-weld-fills-a-cell).

For both jets the direct interpreter agrees with the existing lift on
all runtime states from function entry. The source theorems then apply
the runtime laws for valid inputs. Each `weld` theorem also returns
`Welded`, which records exact sharing and pending reservations. The
pointer model is specific to the deferred cell protocol. General C
pointer arithmetic, casts and memory layout remain outside its scope.

The remaining list proofs live in `Jets.Fragment.Lists`. For example,
`skim_eq` proves equality of the direct and lifted state transformers
for every runtime, gate operation and fuel value. `skim_correct` combines
the checked spelling with the Nock and ownership theorem, and
`skim_entry_correct` covers the core wrapper. The syntax fixes each
loop shape and exposes selected choices such as tail versus head,
retains, predicate polarity, and release operations. In `spin` the
three gains run in any order admitted by the wrapper contract.
The tests in [Checks.lean](Checks.lean) include a missing gate release
that preserves the boolean result but changes the final inventory.

### Interpreting sort

[SortSource.lean](Jets/SortSource.lean) checks the complete file against
the tree in [SortExec.lean](Jets/SortExec.lean). The grammar fixes the
loop shapes, including index progression and the first pivot. The tree
selects operands such as the retained fields, scratch destinations,
copy lengths, recursive slices and pointer passed to free. For any
positive noun width, interpreting this tree agrees with the earlier
model on every state and fuel value. The interpreter reads the fields
of a validated cell through the runtime contract. The descending loop
consumes higher indices first and discards the dead final counter.

[Workspace.lean](Jets/Workspace.lean) checks the two derived pointers
before exposing three equal slices to the array code. Addresses are
slot offsets in this private block. A byte count must divide exactly
into slots. `memcpy_safe` proves that both byte ranges fit, are disjoint
and have representable ends. It also bounds the read by the initialized
prefix and the write by the current view. Allocation lifetime is scoped
to the callback. The final check rejects a missing free.

[QuickSource.lean](Jets/QuickSource.lean) uses the unread suffix for
the scan cursor and the initialized prefix lengths for the two write
cursors. `views` proves that the copies leave exactly the two recursive
arguments separated by the pivot. An empty right slice may start one
past the array. `quick_correct` proves a permutation of handles and
preservation of the caller's roots. These are typed slice operations.
The model assumes the C representation permits copying whole noun
handles and does not formalize general pointer provenance or the
language rules for `restrict`.

### Reproducing the source checks

Run `lake build` from this directory. Lake tracks the source directories
for layers A, B and C. Run `./test-source.sh` for sixteen negative tests
in a temporary copy. They mutate retains in `min` and `flop`, the tail
cursor in `weld`, the copy length in `sort`, the result release in
`spin`, the allocation size in `add`, the high-limb store in `mul`,
an unused slab release in `divide.h`, the destination in `lsh` and the
copy length in `bitwise.h`. Five more edits change a `hew` output pointer,
`sqt` zero fill, a `po` table index, the `muk` free and the `rep` flush.
A separate mutation of the
generated Lean comparison worker must break interpreter equivalence.
[FragmentChecks.lean](Jets/FragmentChecks.lean) also exercises missing
field writes, stale pointers and uses of out-of-scope locals.

### What remains trusted

The source theorem checks a specific tree’s spelling. Its meaning
still depends on our definitions of the fragment, its concrete
syntax, the byte reader, and the semantics assigned to Vere macros,
headers and runtime calls. We have no general C parser correctness
or ISO C semantics theorem. There is no proof about preprocessing,
compiler output or compiled machine code. Other jets keep the source
boundaries described below.

We reviewed [Clift](https://github.com/eisbaw/Clift#trust-model)
(BSD-2-Clause) and [Cerberus](https://github.com/rems-project/cerberus)
([license and exceptions](https://github.com/rems-project/cerberus/blob/master/LICENSE)).
Clift has a larger C subset and trusts its importer and Clang.
Cerberus uses OCaml and Lem. The small direct model lets Lean check
the exact source and reuse the existing ownership model without a
new build dependency. Clift is a candidate for larger functions
with loops, pointers and arrays.

## How the proofs fit together

* [Batteries.lean](Jets/Batteries.lean) contains the formulas printed by
  `vere eval` after compiling the pinned Hoon source. The extraction also
  checks the dependent arms at their axes. [Nock.lean](Jets/Nock.lean)
  gives successful evaluation rules for the [Nock instructions](https://docs.urbit.org/nock/definition)
  these formulas use, with no jet rule. It proves determinism.
  [Order.lean](Jets/Order.lean) and [Lists.lean](Jets/Lists.lean) construct
  evaluations by induction. The only context hypotheses specify actual
  formulas at particular axes. For example, the `lth` proof executes the
  Nock for `dec` down to increments, equality tests and recursive calls.
* [lift.py](lift.py) parses selected function bodies, treating Vere macros
  as API calls, and emits [Lifted.lean](Jets/Lifted.lean). Failed operations
  return `none`. Loops use structural recursion or a depth budget
  to keep the definitions total. [Correct.lean](Jets/Correct.lean) and
  [Weld.lean](Jets/Weld.lean) prove that
  every budget greater than the list length or tree height suffices.
  There is no fixed input-size cutoff.
* [Memory.lean](Jets/Memory.lean) expresses the assumed memory axioms as
  the explicit argument `M : Laws R`. A read or gain needs a path from a
  live root. A release consumes a root. Cell construction consumes two
  roots and produces one. Unification of equal children may change the
  heap while preserving logical handles and root ownership. The inventory
  counts multiplicity and omits immediates. [Ledger.lean](Jets/Ledger.lean)
  proves these hypotheses are satisfiable.
* [Jets.lean](Jets.lean) joins the two sides. The `Jets.Entry` theorems
  cover the registered `u3w` functions on the same core used as the Nock
  subject. The `Jets` theorems cover borrowed `u3q` calls and the available
  consuming `u3k` wrappers. The `tap:in` arm at axis 122 builds an inner
  gate with an empty accumulator. Its jet reads the tree at axis 30.

For a related example, [KNock’s decrement proof](https://github.com/runtimeverification/knock/blob/master/src/tests/test-data/proofs/decrement-spec.k)
uses the K Framework to state the loop invariant. In Lean, `dec_iter`
uses the gap between the target and the counter as its termination
measure. The Nock terms here come from Hoon 135. No K installation is
required.

## How weld fills a cell

[`Jets.Entry.weld`](Jets.lean) proves equivalence to the compiled battery.
The Nock loop only traverses the left input. For lists it computes
`xs ++ ys`. More generally it replaces the left list's terminating zero
with any noun `b`. [`C.weld`, `C.weld_owned` and `C.weld_entry`](Jets/Weld.lean)
give a stronger ownership and sharing postcondition, `Welded`.

The C code links a new cell into the result **before either field is
initialized**. [Deferred.lean](Jets/Deferred.lean) gives this unfinished
object its own type, `Draft`. The generated [loop](Jets/Lifted.lean)
carries both the draft and the symbolic pointer `lit`. Each store checks
the field and the address. For a left list with two elements the states are

| C step | Draft | Remaining writes |
| --- | --- | --- |
| `lit = &pro` | `gap []` | Write `pro` |
| `*lit = u3i_defcons(&hed, &tel)` | `blank` at cell 1 | Fill head 1, then tail 1 |
| `*hed = u3k(x)`, advance `lit` | `gap` at tail 1 | Write tail 1 |
| Link the next cell into tail 1 | `blank` at cell 2 | Fill head 2, then tail 2 |
| Retain `y` and advance | `gap` at tail 2 | Write tail 2 |
| `*lit = u3k(b)` | `full` | None |

At every loop boundary there is one writable slot. Each cell in the
unfinished prefix has one reserved address and one retained head. The
ledger tracks these head credits separately from the caller's original
roots. The final suffix credit closes the gap. For an empty left list
that single write goes straight to `pro`.

`DeferredLaws` assumes that [`u3i_defcons`](../pkg/noun/imprison.c)
reserves a fresh cell, that gains and releases preserve reservations,
and that a reserved cell with two owned children can be accounted for
as one owned cell. The proof applies that last rule one cell at a time
from the suffix back to the root. This is a bookkeeping step in Lean.
The C loop allocates and writes each cell in forward order.

The proof restores the exact incoming reservation list, including any
unrelated pending cells. `Copied` proves that all new cells are distinct,
every head is the original handle, and the suffix is `b` itself. These
properties still hold when `b` is a tail of the first input or the two
arguments are identical. The consuming call requires two input credits
in the latter case.

[Checks.lean](Checks.lean) exercises missing writes, stale pointers,
duplicate writes and missing ownership. The native
[`_test_weld`](../pkg/noun/jets_tests.c) also checks actual pointer
identity and reference counts across releases. Run it from the repository
root with `zig build jets-test` or `zig build -Dmem-dbg=true jets-test`.

## More list and tree operations

[SequenceNock.lean](Jets/SequenceNock.lean) proves the compiled list
loops using the same `dec` as the comparisons. `snag` requires a valid
index for a successful return. For every index past the end, Lean shows
the C model bails and Nock has no successful evaluation. The failure
model erases bail codes. A direct atom has address zero. For an indirect
count the four count-based C routines bail on nonempty inputs even
when Hoon can compute an answer. The source checks for an empty list
first in `scag` and `slag`. These restrictions matter for equivalence.

[Prefixes.lean](Jets/Prefixes.lean) proves that `scag` and `zing` restore
the initial reservation list. Each copied row of `zing` extends a draft
whose value is specified for every possible suffix. The last row is
traversed to check its shape, retained once and attached whole. One
plus the outer length plus the flattened length suffices for every loop.

`WordLaws` assumes `u3i_word` returns an owned atom of the given value.
The model uses modular unsigned arithmetic with modulus `R.wordMod`
(2^32 in the example ledger, 2^64 for VERE64). The tree bound counts
node visits, including repeated visits to shared subtrees. An allocator
bound on distinct physical cells alone would be insufficient for an
arbitrary shared tree. The proofs quantify over all shapes satisfying
the stated count bound.

## Layer C arithmetic and storage

The proofs cover 39 entry points across all 36 C files in [layer C](../pkg/noun/jets/c).
See `Jets.Fragment.LayerC` for the new source theorems and
[CapSource](Jets/CapSource.lean) for `cap`. Most proofs reuse the
corresponding `Jets.Entry` theorem after proving agreement on live cores.
Use `Entry.low` for `end` and `Entry.logic` with `.both`, `.either` or
`.different` for `dis`, `con` or `mix`. Each theorem includes the wrapper
sample and the caller’s root inventory. The count excludes the consuming
`u3kc_*` convenience functions.

[Arithmetic.lean](Jets/Arithmetic.lean) proves the compiled subtraction,
multiplication, division and remainder formulas. The division invariant
is that the returned quotient equals the current counter plus the quotient
of the remaining dividend. [ShiftNock.lean](Jets/ShiftNock.lean) uses
these proofs to show that an atom fits in `b` blocks of size `2^a` bits
exactly when it is less than `2^(2^a*b)`. This also covers zero. The
result justifies both early returns and the bounds on truncated copies.

[AtomMemory.lean](Jets/AtomMemory.lean) adds one local assumption about
finalizing an arbitrary precision atom. The constructor returns the
specified value with one result credit and preserves the other roots.
The ledger implements this contract. A direct atom needs no credit.
When `end` or `cut` returns a whole borrowed atom, the model uses
`u3k` so the caller can release the result independently.

Three kinds of loops need different memory arguments.

* [Shifts.lean](Jets/Shifts.lean) tracks the capacity, initialized length
  and contents of a bare slab. Writes must start at the end of the
  initialized prefix. [Assembly.lean](Jets/Assembly.lean) proves the two
  passes over a live list agree on the total size. [Pack.lean](Jets/Pack.lean)
  proves the second pass leaves exactly the value computed by Nock.
* [BitWords.lean](Jets/BitWords.lean) tracks the remaining input lengths
  and output capacity after each word. For OR and XOR the remaining
  capacity must equal the longer input’s suffix length. The copy is
  modeled in whole words into a fresh slab. AND stops at the shorter
  length. The Nock loop instead consumes a single bit per iteration.
* [BitCount.lean](Jets/BitCount.lean) relates word-local bit indices
  to absolute positions. This justifies skipping zero words in `ctz`
  and ignoring unused high bits in `ham`. [Leading.lean](Jets/Leading.lean)
  handles a partial high word before descending through whole words.

### Scope of the layer C proofs

Each layer C check uses a handwritten, specialized Lean model. For
example, [ChopSource](Jets/ChopSource.lean) interprets the source offset,
length and destination of a chop. The same operands determine the
printed C text. Fixed statements and control flow are built into the
printer and interpreter. The byte equality catches changes to either
part of the source. Review is still needed to check that the interpreter
gives the fixed statements their actual C meaning.

[DvrSource](Jets/DvrSource.lean) runs the shared comparison, retains a
smaller dividend and constructs a cell from the two live results.
For a single-word divisor it boxes the remainder with `u3i_word`. For
long division it checks the 32-bit scratch layout and release or uses
both 64-bit output slabs. The model assumes GMP arithmetic and represents
the two local output pointers as distinct slots in a pair.

[PowNock](Jets/PowNock.lean) proves the recursive call halves the
exponent and that testing the low bit selects the correct product.
[PowSource](Jets/PowSource.lean) checks initialization, an in-place
`mpz_pow_ui` with a representable exponent and consumption by `u3i_mp`.
The GMP operation is a hypothesis. The model tracks whether a local
owns a value and abstracts away GMP’s internal allocations.

For `sew`, three bounded slab writes preserve the prefix and suffix
around the replacement. A zero-width update can share the input.
For `hew`, `hew_outer` connects the compiled outer gate to the closure
whose body is checked by `hew_correct`. A pending cell must remain
available during recursive calls. The ledger proves the stability
property used to complete both fields.

For `rip`, a positive direct step and supported block exponent determine
the load window. The model checks the adjacent word access when a
field crosses a boundary and zero extends the last word. For `rep`,
`repSpace` imposes conservative capacity bounds. A bit slab represents
the flushed words and partial register. The proof splits fields at
word boundaries and counts the final partial store. These are abstract
buffer bounds, without a machine pointer aliasing model. Separate
consuming proofs cover `rip`, `rep`, `swp` and `rev`.

The `swp` proof relates a descending scan to splitting, reversing and
repacking. The `rev` proof tracks ownership between truncation,
reversal and padding. For `rig`, the model checks sharing on equal
sizes and nonoverflow of the direct rounding path. It uses ownership
summaries for arithmetic helpers on the slow path.

For `sqt`, the Nock proof uses a binary search invariant. The C model
assumes GMP's square root and remainder contract and checks 32-bit
scratch storage, 64-bit slabs and initialization of unused limbs.
For `po.c`, the printer checks the case labels and indices against the
syllable tables. The interpreter uses indexed lookup. For `aor`, the
model abstracts byte comparison and follows head-first noun traversal.

[MukNock](Jets/MukNock.lean) proves the compiled hash rounds, tail
and final mixing. The C proof assumes the external MurmurHash3 routine
satisfies `MurmurLaw` on initialized little-endian spans. It checks
the requested prefix, zero-length case and release of temporary storage.
The theorem covers current `u3wc_muk`. The historical `_137` code is
included in the source byte check only.

For `mug`, the model gives the runtime helper `u3r_mug` its canonical
digest specification and abstracts cache effects. The Nock proof
checks the retry limit and recursive cell hashing. The `gor` and
`mor` proofs use digest order and fall back to `dor` on ties.

The proofs assume canonical atoms, valid samples, correct word parameters
(32 or 64 bits, with logarithm 5 or 6) and successful runtime helpers.
In particular, `u3r_met` counts occupied blocks, `u3r_chop` copies a
zero-extended block slice, and word access and slab finalization use
their mathematical specifications.

The results cover successful paths under the size hypotheses in each
theorem. Block exponents must be supported, counts and allocations must
fit, and the C paths requiring direct atoms must receive them. In
particular `can` requires direct widths and `lsh` a direct step. A
`rsh`, `end` or `cut` offset or width may itself exceed a word. The
proofs exclude malformed inputs, unavailable resources and bailout paths.

## Type and formula constructors

[Constructors.lean](Jets/Constructors.lean) checks both argument orders
for the two gains inside a pair or triple. The `cons` proof follows
the two `u3r_p` tests against the immediate tag 1. It retains the
payloads when both arguments are quoted and the whole inputs otherwise.
`core` assumes a coil shaped like `[p q semi chapters]` with
`semi ≠ [0 0]`. The C function checks for this legacy value and aborts
on it for non-void payloads. The translation treats that branch as
failure. For a modern seminoun the first field is a tagged stencil.

[Find.lean](Jets/Find.lean) proves the compiled search and C loops agree
on all proper lists whose haystack length fits a word. The empty needle
returns null. If a partial match reaches the end, Nock stops immediately.
C retries at the next position. The proof shows that no shorter suffix
can match. The model uses the zero result of the existing ordered noun
walk for `u3r_sing`. This abstracts over equality-only shortcuts and the
choice of which equal children are unified. The proof tracks ownership
across these comparisons and through boxing the first matching index.

## Higher-order jets

[GateSpec.lean](Jets/GateSpec.lean) requires a proof for the supplied
gate on each list element. It must produce the same value under unjetted
Nock and `u3j_gate_slam`, consume its sample, return an owned result
with canonical booleans, and preserve the gate, other roots and pending
cells. [Checks.lean](Checks.lean) proves this for a concrete constant
gate and an allocating unit constructor. The application contract says
nothing about iterating over a list.

[lift.py](lift.py) matches complete parsed loop bodies to the shared
translations in [Gates.lean](Jets/Gates.lean) and
[Partition.lean](Jets/Partition.lean). The site owns a retained
gate between prep and lose. Runtime-internal cache metadata is abstract.
The scan proofs cover both the early break and exhaustion paths. The
C and Nock loops agree on the first decisive boolean or the default
answer for an empty list.

[Map.lean](Jets/Map.lean) uses the same draft invariant for four different
ways of emitting zero or one element. `turn` reserves its cell before
invoking the gate. `skim` and `skip` first retain the input twice, once
for the gate and once to keep or release. `murn` retains the payload of
each nonempty unit before releasing the unit. The terminal null is an
immediate, so leaving it in a local variable consumes no heap credit.

[Folds.lean](Jets/Folds.lean) uses a gate contract on pairs of an input
element and any accumulator. Both folds retain the initial accumulator
at axis 13. `roll` consumes the list from the front. `reel` first retains
all elements on a road pile, modeled as a stack. Each pop transfers
exactly one credit into a new sample with the current accumulator.
[FoldNock.lean](Jets/FoldNock.lean) checks the corresponding evaluation
orders against the two different formulas. The tests use a gate returning
its entire sample to distinguish the results.

[Skid.lean](Jets/Skid.lean) handles two open tails. A ghost list of
booleans records which side received each allocation. `Split` proves
that the two sequences of heads and cell addresses interleave to form
the global sequence. `close_both` accounts for each pending cell in
reverse allocation order before transferring both roots to the result
pair. Nock tests the head after partitioning the tail. The common
per-element gate specification justifies the opposite order in C.

[Spin.lean](Jets/Spin.lean) combines a fold and a list builder. The gate
returns a pair of output and new accumulator. Both children must be
retained before releasing the pair. The proof covers all six orders
of the wrapper’s three gains and the consuming call. `SpinLaws` adds
the assumption that ordinary cell allocation preserves open reservations.
The ledger satisfies this condition. Compiled Nock reverses its accumulated
list with `flop`, while C writes a forward chain of deferred cells.

## Sort and temporary storage

[Entry.sort](Jets/Sort.lean) connects the public wrapper to the compiled
battery. [SortNock.lean](Jets/SortNock.lean) evaluates the first-pivot
recursion using the compiled `skid` and `weld` arms. For lists of at least
two elements, `SortCalls` requires agreement on each pair of input members.
Empty and singleton lists bypass the comparator. Equivalence holds even
for a comparator that always returns yes. A separate sortedness claim
would need ordering laws.

[Raw.lean](Jets/Raw.lean) models a fresh private allocation of three
equal regions. The caller supplies the noun width in bytes and the
modulus of `size_t`. The list length must fit a `c3_w` and the allocation
size must fit a `size_t`, corresponding to the static assertions in
[sort.c](../pkg/noun/jets/b/sort.c). The model assumes successful,
aligned allocation disjoint from the noun heap. The scope checks that
freeing the base leaves no live block on successful return.

[SortLoop.lean](Jets/SortLoop.lean) represents each subarray by its
offset and contents. Each partition starts with two empty scratch
prefixes, so stale slots from a previous partition cannot be read.
`copy_ok` proves both copies succeed and reconstruct the partition around
the pivot. The checks cover initialized sources, disjoint ranges and
destination bounds, including zero-length copies. `bytes_safe` transports
the slot bounds to byte offsets.

The key ownership step in [Quick.lean](Jets/Quick.lean) is a permutation
of the actual handles. Each input occurrence contributes one retained
reference. Scratch writes and `memcpy` duplicate bits without acquiring
credits. Even when several elements share an address, the permutation
lets the descending loop transfer exactly those credits into the output
cells. The caller keeps the input list, gate and other roots.

## Limits and lessons

The C front end covers a small subset. It strips includes, recognizes
specific macro calls and handles pointer assignments in `weld`, `scag` and `zing`
through the draft protocol above.
It does not verify preprocessing, C undefined behavior, the compiler or
the linked binary. [API.lean](Jets/API.lean) models projections, the
ordered branch of `_cr_sing_walk` and the other runtime helpers by hand.
The recursion stack stands in for the C pile.
[Words.lean](Jets/Words.lean) proves the comparison summary from the
tag check, length comparison and high-to-low scan on canonical atom
buffers, assuming equal raw handles denote equal values. The C check
fingerprints the reviewed comparison, projection, gate and allocation
helpers to catch changes.

The memory proof concerns ownership at the API boundary. It assumes
valid representations, enough space and correct primitive operations,
including internal edge counts and deferred losses during unification.
It does not verify physical addresses, road transitions, stack capacity,
allocation failure, malformed samples, bail cleanup or jet registration.
The Nock rules and the Hoon compiler’s output are also trusted.

The main difficulty in `flop` was keeping the input borrowed while
transferring the accumulator. Removing `u3k(i)` still gives the right
mathematical list, but fails the ownership proof for the first nonempty
case. In `tap:in`, the left recursive call must also work with an extra
outstanding reference when C evaluates `u3k(n_a)` first. In `dor`, the
cost moved into the shared comparison helper. In `weld`, the key
invariant is the location of the next writable slot. The same technique works
for two simultaneous open tails in `skid`. General tree builders can
have a variable number of partially filled branches at once.
