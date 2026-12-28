# Jet equivalence in Lean 4

Start with [`Jets.Entry.flop`](Jets.lean). Given a live core with a proper
list sample and the expected `homo` arm, the modeled `u3wb_flop` returns
the unique result of running the compiled Nock battery. It leaves the
caller’s roots intact and transfers one owned result to the caller. The
proof works for every list length and arbitrary noun elements, including
shared elements.

This is a source-level experiment. Lean checks a translation of selected C
functions against concrete Nock formulas. The C translation, the extraction
of the formulas and the runtime contracts are trust boundaries.

| Layer | Jet | Input domain | Main proof obligation |
| --- | --- | --- | --- |
| A | [lth](../pkg/noun/jets/a/lth.c) | Two atoms | Compare words against a Nock loop that repeatedly decrements both atoms |
| A | [min](../pkg/noun/jets/a/min.c) | Two atoms | Keep the selected operand alive when releasing both inputs, including aliases |
| B | [flop](../pkg/noun/jets/b/flop.c) | A proper list | Retain each borrowed head and transfer the accumulator into the new cell |
| C | [dor](../pkg/noun/jets/c/dor.c) | Any two nouns | Compare heads before tails and only unify equal children |
| D | [tap:in](../pkg/noun/jets/d/in_tap.c) | Any well-formed tree | Visit right, node, left in the result, accounting for both C argument evaluation orders |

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
  return `none`. The loop and recursive calls have a depth budget to keep
  the definitions total. [Correct.lean](Jets/Correct.lean) proves that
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

## Limits and lessons

The C front end covers a small subset. It strips includes, recognizes
specific macro calls and models the loop in `flop` with two live variables.
It does not verify preprocessing, C undefined behavior, the compiler or
the linked binary. [API.lean](Jets/API.lean) models projections, the
ordered branch of `_cr_sing_walk` and the other runtime helpers by hand.
The recursion stack stands in for the C pile.
[Words.lean](Jets/Words.lean) proves the comparison summary from the
tag check, length comparison and high-to-low scan on canonical atom
buffers, assuming equal raw handles denote equal values. The C check
fingerprints the reviewed comparison helpers to catch changes.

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
cost moved into the shared comparison helper. A useful next experiment
is `weld`, where `u3i_defcons` exposes a partially initialized cell.
That needs a contract for writing each slot exactly once before publishing
the completed noun.
