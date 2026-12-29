import Jets.DivSource
import Jets.MulSource

namespace Jets.Fragment.Arith
open C

/-- The road allocator supplies a word-aligned base. Offsets here
    are in 32-bit words. Aligning up consumes at most the pad word. -/
def aligned (addr : Nat) := addr + addr%2

theorem align_ok (addr len : Nat) :
    aligned addr % 2 = 0 ∧ addr ≤ aligned addr ∧
    aligned addr + 2*len ≤ addr + (2*len+1) := by
  unfold aligned
  omega

/-- The first two fields are input widths. The last two are writable
    output widths (one empty for multiplication). Intervals are half
    open in units of GMP limbs. -/
structure Partition (n m q r len : Nat) : Prop where
  allocated : scratch.usable len = true
  readable : 0 < n ∧ 0 < m
  writable : 0 < q
  disjoint : 0 < n ∧ n < n+m ∧ n+m < n+m+q ∧ n+m+q ≤ len
  endOfBlock : n+m+q+r = len
  /-- Size in bytes, including the possible road alignment word. -/
  bytes : 8*len+4 < W

theorem scratch_bytes {a b len : Nat} (fit : Fits 5 a b)
    (room : len ≤ 2*(wordCount 6 a + wordCount 6 b)) : 8*len + 4 < W := by
  have lim : 8*(wordCount 5 a + wordCount 5 b + 2) < W := fit
  rw [← half,← half] at room
  unfold W at lim ⊢
  omega

/-- The product begins at b_lim_l + b_lim_i. Exchanging the two
    inputs also exchanges their allocation lengths. -/
theorem product_layout {a b : Nat} (fit : Fits 5 a b) :
    let n := wordCount 6 a
    let m := wordCount 6 b
    Partition n m (n+m) 0 (2*(n+m)) ∧ Partition m n (m+n) 0 (2*(n+m)) := by
  have p := count_pos 6 a
  have t := count_pos 6 b
  have block := usable fit (Nat.le_refl _)
  have bytes := scratch_bytes fit (Nat.le_refl _)
  constructor <;> constructor <;> first | exact block | exact bytes | omega

/-- The quotient starts after both inputs. The remainder starts at
    q_lim_l + q_lim_i. Its last limb is the last allocated limb. -/
theorem division_layout {a b : Nat} (fit : Fits 5 a b) (ge : b ≤ a) :
    let n := wordCount 6 a
    let m := wordCount 6 b
    Partition n m (n-m+1) m (n+m+(n-m+1)+m) := by
  have p := count_pos 6 a
  have t := count_pos 6 b
  have room : wordCount 6 a + wordCount 6 b + (wordCount 6 a - wordCount 6 b + 1) +
      wordCount 6 b ≤ 2*(wordCount 6 a + wordCount 6 b) := by omega
  have ord := count_mono 6 ge
  exact ⟨usable fit room,⟨p,t⟩,by omega,by omega,rfl,scratch_bytes fit room⟩

/-- Loading n words clears the high 32 bits when n is odd.
    The entire memcpy and the preceding last-limb store fit. -/
theorem load_layout (n : Nat) (pos : 0 < n) :
    let limbs := (n+1)/2
    limbs-1 < limbs ∧ 4*n ≤ 8*limbs ∧ 8*limbs - 4*n = 4*(n%2) := by
  dsimp
  omega

/-- For mpn_divrem_1 the quotient consumes n limbs and the returned
    remainder fits one. mpn_mod_1 needs no output pointer. -/
theorem single_layout {g : GMP} (G : GmpLaws g) (a d : Nat) (pos : 0 < d) (small : d < L) :
    let n := wordCount 6 a
    let out := g.divrem1 a n d
    out.1 < L^n ∧ out.2 < L ∧ g.mod1 a n d < L := by
  dsimp
  rw [G.divrem1 (count_pos 6 a) (bound 6 a) pos small,
    G.mod1 (count_pos 6 a) (bound 6 a) pos small]
  have rem := Nat.lt_trans (Nat.mod_lt a pos) small
  exact ⟨Nat.lt_of_le_of_lt (Nat.div_le_self a d) (bound 6 a),rem,rem⟩

end Jets.Fragment.Arith
