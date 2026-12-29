import Jets.SequenceNock
import Jets.Equivalence

namespace Jets

def Tree.size : Tree → Nat
  | .empty => 0
  | .node _ l r => 1 + l.size + r.size

namespace Nock

private def lentLoop := body (match Battery.lent with
  | .cell _ (.cell _ f) => f
  | _ => 0)

private theorem lent_iter (xs : List Noun) (n : Nat) (ctx : Noun) :
    Eval (lentLoop ◃ .atom n ◃ Battery.lent ◃ list xs ◃ ctx) lentLoop
      (.atom (n + xs.length)) := by
  induction xs generalizing n with
  | nil => exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | cons _ xs ih =>
    rw [List.length_cons, show n + (xs.length + 1) = n + 1 + xs.length by omega]
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.call (.set (.axis rfl) (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl) rfl (ih (n+1)))

theorem lent (xs : List Noun) (ctx : Noun) :
    Eval (Battery.lent ◃ list xs ◃ ctx) Battery.lent (.atom xs.length) := by
  have init := lent_iter xs 0 ctx
  rw [Nat.zero_add] at init
  exact .push .const (.push .const (.call (.axis rfl) rfl init))

theorem add {ctx : Noun} (h : HasDec ctx) (a b : Nat) :
    Eval (Battery.add ◃ (.atom a ◃ .atom b) ◃ ctx) Battery.add (.atom (a+b)) := by
  induction a generalizing b with
  | zero =>
    rw [Nat.zero_add]
    exact .yes (.same .const (.axis rfl)) (.axis rfl)
  | succ a ih =>
    rw [show a + 1 + b = a + (b+1) by omega]
    exact .no (.diff .const (.axis rfl) (by intro e; cases e))
      (.call (.set (.pair (call_dec h a 28 rfl rfl) (.inc (.axis rfl))) (.axis rfl) rfl)
        rfl (ih (b+1)))

def HasAdd (ctx : Noun) := slot 36 ctx = some Battery.mkAdd ∧ HasDec ctx

def wytLoop := body (match Battery.wyt with
  | .cell _ (.cell f _) => f
  | _ => 0)

theorem wyt_iter {ctx : Noun} (h : HasAdd ctx) (tree : Tree) (bat extra : Noun) :
    Eval (wytLoop ◃ bat ◃ tree.noun ◃ extra ◃ ctx) wytLoop (.atom tree.size) := by
  induction tree with
  | empty => exact .yes (.same .const (.axis rfl)) .const
  | node _ l r il ir =>
    rw [Tree.size, show 1 + l.size + r.size = l.size + r.size + 1 by omega]
    exact .no (.diff .const (.axis rfl) (by intro e; cases e)) (.inc
      (.push (.call (.axis rfl) h.1
        (.seq (.push .const (.pair .const (.axis rfl))) (.hint .const (.axis rfl))))
        (.call (.set (.pair
          (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl il))
          (.seq (.axis rfl) (.call (.set (.axis rfl) (.axis rfl) rfl) rfl ir)))
          (.axis rfl) rfl) rfl (add h.2 l.size r.size))))

theorem wyt {ctx : Noun} (h : HasAdd ctx) (tree : Tree) (bat extra : Noun) :
    Eval (bat ◃ tree.noun ◃ extra ◃ ctx) Battery.wyt (.atom tree.size) :=
  .seq (.push .const (.hint .const (.axis rfl)))
    (.call (.axis rfl) rfl (wyt_iter h tree bat extra))

end Nock

open C
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a : Ref}
  {xs : List Noun} {tree : Tree} {bat extra ctx : Noun}
  (M : WordLaws R)
include M

private theorem lent_iter (own : Own R s rs) (live : Live rs a) (input : a.val = list xs)
    (n : Nat) (fits : n + xs.length < R.wordMod) :
    Returns R s (lentLoop R (xs.length+1) a n) (.atom (n + xs.length)) rs := by
  induction xs generalizing a n with
  | nil =>
    obtain ⟨i, t, run, post⟩ := M.word (n := n) own fits
    exact ⟨_, t, by simp [lentLoop, input, list, run], rfl, post⟩
  | cons x xs ih =>
    obtain ⟨_, _, _, rfl, _, tail⟩ := Entry.asCell input
    rw [List.length_cons] at fits
    obtain ⟨r, t, run, value, post⟩ := ih live.tail tail (n+1) (by omega)
    refine ⟨r, t, ?_, by rw [value, List.length_cons]; congr 1; omega, post⟩
    have nz : (0 : Noun) ≠ list (x :: xs) := by intro e; cases e
    rw [List.length_cons, lentLoop, input, ite_eq_left nz]
    simp [u3t, StateT.run_bind, read_cell M.toLaws own live, Nat.mod_eq_of_lt
      (show n+1 < R.wordMod by omega), run]

private theorem lent_run (own : Own R s rs) (live : Live rs a) (input : a.val = list xs)
    (fits : xs.length < R.wordMod) :
    Returns R s (u3qb_lent R (xs.length+1) a) (.atom xs.length) rs := by
  simpa only [u3qb_lent, Nat.zero_add] using lent_iter M own live input 0 (by omega)

theorem lent (own : Own R s rs) (live : Live rs a) (input : a.val = list xs)
    (fits : xs.length < R.wordMod) (ctx : Noun) :
    Equivalent R s (u3qb_lent R (xs.length+1) a) rs
      (Battery.lent ◃ list xs ◃ ctx) Battery.lent :=
  agree (lent_run M own live input fits) (Nock.lent xs ctx)

theorem lent_owned (own : Own R s (a :: rs)) (input : a.val = list xs)
    (fits : xs.length < R.wordMod) (ctx : Noun) :
    Equivalent R s (u3kb_lent R (xs.length+1) a) rs
      (Battery.lent ◃ list xs ◃ ctx) Battery.lent :=
  agree (consume M.toLaws (lent_run M own (.root (.head _)) input fits)) (Nock.lent xs ctx)

private theorem wyt_iter {fuel : Nat} (bound : height tree < fuel) (own : Own R s rs)
    (live : Live rs a) (input : a.val = tree.noun) (fits : tree.size < R.wordMod) :
    (_wyt_in R fuel a).run s = some (tree.size, s) := by
  induction tree generalizing a fuel with
  | empty =>
    cases fuel with
    | zero => omega
    | succ => simp [_wyt_in, input, Tree.noun, Tree.size]
  | node x l r il ir =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      rw [height] at bound
      rw [Tree.size] at fits
      obtain ⟨_, _, _, rfl, _, pair⟩ := Entry.asCell input
      obtain ⟨_, _, _, rfl, left, right⟩ := Entry.asCell pair
      have nz : (0 : Noun) ≠ (Tree.node x l r).noun := by intro e; cases e
      rw [_wyt_in]
      simp [input, nz, StateT.run_bind, read_trel M.toLaws own live,
        il (fuel := fuel) (by omega) live.tail.head left (by omega),
        ir (fuel := fuel) (by omega) live.tail.tail right (by omega), Tree.size,
        Nat.mod_eq_of_lt fits]

private theorem wyt_run (own : Own R s rs) (live : Live rs a) (input : a.val = tree.noun)
    (fits : tree.size < R.wordMod) :
    Returns R s (u3qdi_wyt R (height tree+1) a) (.atom tree.size) rs := by
  obtain ⟨i, t, run, post⟩ := M.word own fits
  refine ⟨_, t, ?_, rfl, post⟩
  simp [u3qdi_wyt, StateT.run_bind, wyt_iter M (Nat.lt_succ_self _) own live input fits, run]

theorem wyt (own : Own R s rs) (live : Live rs a) (input : a.val = tree.noun)
    (fits : tree.size < R.wordMod) (bat extra : Noun) (h : Nock.HasAdd ctx) :
    Equivalent R s (u3qdi_wyt R (height tree+1) a) rs
      (bat ◃ tree.noun ◃ extra ◃ ctx) Battery.wyt :=
  agree (wyt_run M own live input fits) (Nock.wyt h tree bat extra)

namespace Entry
variable {cor : Ref} (own : Own R s rs) (live : Live rs cor)
include own live

theorem lent (input : cor.val = Battery.lent ◃ list xs ◃ ctx) (fits : xs.length < R.wordMod) :
    Equivalent R s (u3wb_lent R (xs.length+1) cor) rs cor.val Battery.lent := by
  rw [input]
  obtain ⟨_, _, _, _, _, rfl, x⟩ := unary input
  refine replace (Jets.lent M own live.tail.head x fits ctx) ?_
  simp [u3wb_lent, sample, u3h, u3t, StateT.run_bind, read_cell M.toLaws own live,
    read_cell M.toLaws own live.tail]

theorem wyt (input : cor.val = Nock.wytLoop ◃ bat ◃ tree.noun ◃ extra ◃ ctx)
    (fits : tree.size < R.wordMod) (h : Nock.HasAdd ctx) :
    Equivalent R s (u3wdi_wyt R (height tree+1) cor) rs cor.val Nock.wytLoop := by
  rw [input]
  obtain ⟨_, _, _, rfl, _, outer⟩ := asCell input
  obtain ⟨_, _, _, rfl, _, inner⟩ := asCell outer
  obtain ⟨_, _, _, rfl, value, _⟩ := asCell inner
  refine replace (agree (wyt_run M own live.tail.tail.head value fits)
    (Nock.wyt_iter h tree bat extra)) ?_
  simp [u3wdi_wyt, u3h, u3t, StateT.run_bind, read_cell M.toLaws own live,
    read_cell M.toLaws own live.tail, read_cell M.toLaws own live.tail.tail]

end Entry
end Jets
