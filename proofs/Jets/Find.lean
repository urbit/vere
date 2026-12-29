import Jets.Equivalence
import Jets.SequenceNock

namespace Jets

/-- The empty needle never matches, even against the empty list. -/
def starts : List Noun → List Noun → Bool
  | x :: xs, y :: ys => if x = y then if xs = [] then true else starts xs ys else false
  | _, _ => false

def search (needle : List Noun) : List Noun → Nat → Noun
  | [], _ => 0
  | y :: ys, i =>
    if starts needle (y :: ys) then 0 ◃ .atom i else search needle ys (i+1)

private theorem empty_search (ys : List Noun) (i : Nat) : search [] ys i = 0 := by
  induction ys generalizing i with
  | nil => rfl
  | cons _ _ ih => exact ih _

private theorem too_long {xs ys : List Noun} (h : ys.length < xs.length) :
    starts xs ys = false := by
  induction xs generalizing ys with
  | nil => simp at h
  | cons x xs ih =>
    cases ys with
    | nil => rfl
    | cons y ys =>
      simp only [List.length_cons] at h
      have nz : xs ≠ [] := by intro e; simp [e] at h
      simp [starts, nz, ih (ys := ys) (by omega)]

private theorem exhausted {xs ys : List Noun} (h : ys.length < xs.length) (i : Nat) :
    search xs ys i = 0 := by
  induction ys generalizing i with
  | nil => rfl
  | cons y ys ih =>
    rw [search, too_long h, ite_eq_right (by decide)]
    exact ih (by simp at h; omega) _

namespace Nock

private def next : Noun → Noun
  | .cell _ (.cell _ k) => k
  | _ => 0

private def outer := body (next Battery.find)
private def inner := body (next outer)

/-- The inner loop can restart at the next position of the original
    haystack. On exhaustion Nock exits without trying shorter suffixes. -/
private theorem probe (xs ys : List Noun) (i : Nat) (needle y rest ctx miss : Noun)
    (short : ys.length < xs.length → miss = 0)
    (retry : Eval (outer ◃ .atom (i+1) ◃ Battery.find ◃ (needle ◃ rest) ◃ ctx) outer miss) (nonempty : xs ≠ []) :
    Eval (inner ◃ (list xs ◃ list ys) ◃ outer ◃ .atom i ◃ Battery.find ◃
      (needle ◃ y ◃ rest) ◃ ctx) inner (if starts xs ys then 0 ◃ .atom i else miss) := by
  induction xs generalizing ys with
  | nil => contradiction
  | cons x xs ih =>
    cases ys with
    | nil =>
      rw [short (by simp)]
      exact .yes (.no (.diff .const (.axis rfl) (by intro e; cases e))
        (.yes (.same .const (.axis rfl)) .const)) .const
    | cons z zs =>
      refine .no (.no (.diff .const (.axis rfl) (by intro e; cases e))
        (.no (.diff .const (.axis rfl) (by intro e; cases e)) .const)) ?_
      rw [starts]
      by_cases e : x = z
      · subst z
        refine .yes (.same (.axis rfl) (.axis rfl)) ?_
        by_cases empty : xs = []
        · subst xs
          simp only [ite_true]
          exact .yes (.same .const (.axis rfl)) (.pair .const (.axis rfl))
        · rw [ite_eq_left rfl, ite_eq_right empty]
          have nz : (0 : Noun) ≠ list xs := by
            cases xs with
            | nil => contradiction
            | cons => intro e; cases e
          exact .no (.diff .const (.axis rfl) nz)
            (.call (.set (.pair (.axis rfl) (.axis rfl)) (.axis rfl) rfl) rfl
              (ih zs (fun h => short (by simpa using h)) empty))
      · rw [ite_eq_right e]
        exact .no (.diff (.axis rfl) (.axis rfl) e)
          (.call (.set (.axis rfl) (.set (.inc (.axis rfl)) (.axis rfl) rfl) rfl) rfl retry)

private theorem find_iter (xs ys : List Noun) (i : Nat) (ctx : Noun) :
    Eval (outer ◃ .atom i ◃ Battery.find ◃ (list xs ◃ list ys) ◃ ctx) outer (search xs ys i) := by
  induction ys generalizing i with
  | nil =>
    refine .push (.pair (.axis rfl) (.axis rfl)) (.push .const (.call (.axis rfl) rfl ?_))
    cases xs with
    | nil => exact .yes (.yes (.same .const (.axis rfl)) .const) .const
    | cons => exact .yes (.no (.diff .const (.axis rfl) (by intro e; cases e))
        (.yes (.same .const (.axis rfl)) .const)) .const
  | cons y ys ih =>
    refine .push (.pair (.axis rfl) (.axis rfl)) (.push .const (.call (.axis rfl) rfl ?_))
    by_cases nz : xs = []
    · subst xs
      rw [empty_search]
      exact .yes (.yes (.same .const (.axis rfl)) .const) .const
    · exact probe xs (y :: ys) i (list xs) y (list ys) ctx _
        (fun h => exhausted (by simp at h; omega) _) (ih (i+1)) nz

theorem find (xs ys : List Noun) (ctx : Noun) :
    Eval (Battery.find ◃ (list xs ◃ list ys) ◃ ctx) Battery.find (search xs ys 0) :=
  .push .const (.push .const (.call (.axis rfl) rfl (find_iter xs ys 0 ctx)))

end Nock

open C
variable {H : Type} {R : Runtime H} {s : H} {rs : List Ref} {a b : Ref}
  {xs ys : List Noun} {fuel : Nat} (M : WordLaws R)
include M

private theorem match_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (left : a.val = list xs) (right : b.val = list ys)
    (nx : xs ≠ []) (ny : ys ≠ []) (bound : ys.length < fuel) :
    ∃ t, (findMatch R fuel a b).run s = some (starts xs ys,t) ∧ Own R t rs := by
  induction ys generalizing xs a b s fuel with
  | nil => contradiction
  | cons y ys ih =>
    cases fuel with
    | zero => omega
    | succ fuel =>
      cases xs with
      | nil => contradiction
      | cons x xs =>
        obtain ⟨_, u, n, rfl, rfl, hn⟩ := Entry.asCell left
        obtain ⟨_, v, h, rfl, rfl, hh⟩ := Entry.asCell right
        obtain ⟨t, cmp, post⟩ := rift_correct M.toLaws own ha.head hb.head
        rw [findMatch, starts]
        by_cases e : u.val = v.val
        · have eq := (rift_zero _ _).mpr e
          rw [ite_eq_left e]
          by_cases empty : xs = []
          · subst xs
            exact ⟨t, by simp [StateT.run_bind, read_cell M.toLaws own ha,
              read_cell M.toLaws own hb, cmp, eq, hn, list], post⟩
          have nz : (0 : Noun) ≠ n.val := by
            rw [hn]; cases xs with
            | nil => contradiction
            | cons => intro he; cases he
          rw [ite_eq_right empty]
          by_cases stop : ys = []
          · subst ys
            refine ⟨t, ?_, post⟩
            rw [too_long (by cases xs <;> simp_all only [ne_eq, not_true_eq_false,
              List.length_nil, List.length_cons, Nat.zero_lt_succ])]
            simp [StateT.run_bind, read_cell M.toLaws own ha, read_cell M.toLaws own hb,
              cmp, eq, nz, hh, list]
          have more : (0 : Noun) ≠ h.val := by
            rw [hh]; cases ys with
            | nil => contradiction
            | cons => intro he; cases he
          obtain ⟨w, run, done⟩ := ih (fuel := fuel) post ha.tail hb.tail hn hh empty stop
            (by simpa using bound)
          exact ⟨w, by simp [StateT.run_bind, read_cell M.toLaws own ha, read_cell M.toLaws own hb,
            cmp, eq, nz, more, run], done⟩
        · have ne := mt (rift_zero _ _).mp e
          exact ⟨t, by simp [StateT.run_bind, read_cell M.toLaws own ha, read_cell M.toLaws own hb,
            cmp, ne, e], post⟩

private theorem search_run (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (left : a.val = list xs) (right : b.val = list ys) (nx : xs ≠ [])
    (i : Nat) (fits : i + ys.length < R.wordMod) :
    Returns R s (findLoop R (ys.length+1) a b i) (search xs ys i) rs := by
  induction ys generalizing b i s with
  | nil => exact ⟨nul, s, by simp [findLoop, right, list], rfl, own.nul⟩
  | cons y ys ih =>
    obtain ⟨_, _, t, rfl, _, tail⟩ := Entry.asCell right
    obtain ⟨u, run, post⟩ := match_run M own ha hb left right nx (by simp) (Nat.lt_succ_self _)
    rw [List.length_cons] at run fits
    rw [List.length_cons, findLoop, search]
    have nz : (0 : Noun) ≠ list (y :: ys) := by intro e; cases e
    cases test : starts xs (y :: ys) with
    | true =>
      obtain ⟨j, v, box, held⟩ := M.word (n := i) post (by omega)
      obtain ⟨k, w, alloc, done⟩ := M.cons held.nul
      rw [test] at run
      refine ⟨_, w, ?_, rfl, done⟩
      simp [right, nz, StateT.run_bind, run, box, alloc]
    | false =>
      obtain ⟨r, v, loop, value, done⟩ := ih post hb.tail tail (i+1) (by omega)
      rw [test] at run
      refine ⟨r, v, ?_, value, done⟩
      simp [right, nz, StateT.run_bind, run, u3t, read_cell M.toLaws post hb,
        Nat.mod_eq_of_lt (show i+1 < R.wordMod by omega), loop]

theorem find (own : Own R s rs) (ha : Live rs a) (hb : Live rs b)
    (left : a.val = list xs) (right : b.val = list ys) (fits : ys.length < R.wordMod) (ctx : Noun) :
    Equivalent R s (u3qb_find R (ys.length+1) a b) rs
      (Battery.find ◃ (list xs ◃ list ys) ◃ ctx) Battery.find := by
  refine agree ?_ (Nock.find xs ys ctx)
  cases xs with
  | nil =>
    refine ⟨nul, s, by simp [u3qb_find, left, list], ?_, own.nul⟩
    rw [empty_search]; rfl
  | cons =>
    have nz : (0 : Noun) ≠ a.val := by rw [left]; intro e; cases e
    rw [u3qb_find, ite_eq_right nz]
    exact search_run M own ha hb left right (by simp) 0 (by omega)

theorem Entry.find {cor : Ref} {ctx : Noun} (own : Own R s rs) (live : Live rs cor)
    (core : cor.val = Battery.find ◃ (list xs ◃ list ys) ◃ ctx) (fits : ys.length < R.wordMod) :
    Equivalent R s (u3wb_find R (ys.length+1) cor) rs cor.val Battery.find := by
  rw [core]
  obtain ⟨_, _, _, _, _, _, _, rfl, x, y⟩ := binary core
  refine replace (Jets.find M own live.tail.head.head live.tail.head.tail x y fits ctx) ?_
  simp [u3wb_find, sample, u3h, u3t, StateT.run_bind, read_cell M.toLaws own live,
    read_cell M.toLaws own live.tail, read_cell M.toLaws own live.tail.head]

end Jets
