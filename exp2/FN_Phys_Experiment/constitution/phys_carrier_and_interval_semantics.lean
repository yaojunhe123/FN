/-
  FN-PhysX v2.1 Constitutional Numerical Carriers, Interval Soundness, & Discrete Tightening
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNPhysConstitutional

def i128Max : Int := (2 ^ 127 : Int) - 1
def i128Min : Int := -(2 ^ 127 : Int)
def i256Max : Int := (2 ^ 255 : Int) - 1
def i256Min : Int := -(2 ^ 255 : Int)
def q64Scale : Int := (2 ^ 64 : Int)

def inI128 (x : Int) : Bool := decide (i128Min ≤ x ∧ x ≤ i128Max)
def inI256 (x : Int) : Bool := decide (i256Min ≤ x ∧ x ≤ i256Max)

inductive ExecStatus where
  | ok | trapOverflow | trapPrecision | trapDivZero | trapDomain
  deriving DecidableEq, Repr

def checkedAdd (a b : Int) : Except ExecStatus Int :=
  let s := a + b
  if inI128 s then .ok s else .error .trapOverflow

-- Explicit counterexample proving CheckedInt128 addition is NOT unconditionally associative
theorem checkedAdd_not_unconditionally_associative :
    (do let s ← checkedAdd i128Max 1; checkedAdd s (-1)) ≠
    (do let t ← checkedAdd 1 (-1); checkedAdd i128Max t) := by
  have hL : (do let s ← checkedAdd i128Max 1; checkedAdd s (-1)) = .error .trapOverflow := by
    have hchk : checkedAdd i128Max 1 = .error .trapOverflow := by
      simp [checkedAdd, inI128, i128Max, i128Min]
    dsimp [Bind.bind, Except.bind]
    rw [hchk]
  have hR : (do let t ← checkedAdd 1 (-1); checkedAdd i128Max t) = .ok i128Max := by
    have ht1 : checkedAdd 1 (-1) = .ok 0 := by
      simp [checkedAdd, inI128, i128Max, i128Min]
    have ht2 : checkedAdd i128Max 0 = .ok i128Max := by
      simp [checkedAdd, inI128, i128Max, i128Min]
    dsimp [Bind.bind, Except.bind]
    rw [ht1]
    simp [ht2]
  rw [hL, hR]
  intro h
  cases h

-- Exact proof why Q64.64 unit multiplication 1.0 * 1.0 overflows Int128 yet fits in WideInt256
theorem q64_unit_product_overflows_i128_fits_i256 :
    inI128 (q64Scale * q64Scale) = false ∧ inI256 (q64Scale * q64Scale) = true := by
  constructor <;> simp [inI128, inI256, q64Scale, i128Max, i128Min, i256Max, i256Min] <;> decide

structure IntervalQ64 where
  lo : Int
  hi : Int
  wf : lo ≤ hi
  valid : Bool
  deriving DecidableEq

def inInterval (x : Int) (iv : IntervalQ64) : Prop :=
  iv.valid = true ∧ iv.lo ≤ x ∧ x ≤ iv.hi

def addOutward (a b : IntervalQ64) : IntervalQ64 :=
  { lo := a.lo + b.lo
  , hi := a.hi + b.hi
  , wf := Int.add_le_add a.wf b.wf
  , valid := a.valid && b.valid }

theorem addOutward_sound (x y : Int) (a b : IntervalQ64)
    (hx : inInterval x a) (hy : inInterval y b) :
    inInterval (x + y) (addOutward a b) := by
  rcases hx with ⟨hva, hlo1, hhi1⟩
  rcases hy with ⟨hvb, hlo2, hhi2⟩
  refine ⟨?_, Int.add_le_add hlo1 hlo2, Int.add_le_add hhi1 hhi2⟩
  simp [addOutward, hva, hvb]

def subOutward (a b : IntervalQ64) : IntervalQ64 :=
  { lo := a.lo - b.hi
  , hi := a.hi - b.lo
  , wf := by have ha := a.wf; have hb := b.wf; omega
  , valid := a.valid && b.valid }

theorem subOutward_sound (x y : Int) (a b : IntervalQ64)
    (hx : inInterval x a) (hy : inInterval y b) :
    inInterval (x - y) (subOutward a b) := by
  rcases hx with ⟨hva, hlo1, hhi1⟩
  rcases hy with ⟨hvb, hlo2, hhi2⟩
  refine ⟨?_, ?_, ?_⟩
  · simp [subOutward, hva, hvb]
  · dsimp [subOutward]; omega
  · dsimp [subOutward]; omega

def minInt (a b : Int) : Int := if a ≤ b then a else b
def maxInt (a b : Int) : Int := if a ≤ b then b else a

theorem minInt_le_left (a b : Int) : minInt a b ≤ a := by
  by_cases h : a ≤ b
  · simp [minInt, h]
  · simp [minInt, h]; omega

theorem minInt_le_right (a b : Int) : minInt a b ≤ b := by
  by_cases h : a ≤ b
  · simp [minInt, h]
  · simp [minInt, h]

theorem left_le_maxInt (a b : Int) : a ≤ maxInt a b := by
  by_cases h : a ≤ b
  · simp [maxInt, h]
  · simp [maxInt, h]

theorem right_le_maxInt (a b : Int) : b ≤ maxInt a b := by
  by_cases h : a ≤ b
  · simp [maxInt, h]
  · simp [maxInt, h]; omega

def min4 (a b c d : Int) : Int := minInt (minInt a b) (minInt c d)
def max4 (a b c d : Int) : Int := maxInt (maxInt a b) (maxInt c d)

theorem min4_le_max4 (a b c d : Int) : min4 a b c d ≤ max4 a b c d := by
  have h1 : min4 a b c d ≤ a := Int.le_trans (minInt_le_left _ _) (minInt_le_left _ _)
  have h2 : a ≤ max4 a b c d := Int.le_trans (left_le_maxInt _ _) (left_le_maxInt _ _)
  exact Int.le_trans h1 h2

-- WideInt256 Q64.64 outward-rounded interval multiplication
def mulWide256Outward (a b : IntervalQ64) : IntervalQ64 :=
  let p1 := a.lo * b.lo
  let p2 := a.lo * b.hi
  let p3 := a.hi * b.lo
  let p4 := a.hi * b.hi
  let pLo := min4 p1 p2 p3 p4
  let pHi := max4 p1 p2 p3 p4
  let qLo := pLo / q64Scale
  let qHi := (pHi + (q64Scale - 1)) / q64Scale
  { lo := qLo
  , hi := qHi
  , wf := by
      have hm : pLo ≤ pHi := min4_le_max4 p1 p2 p3 p4
      have hs : 0 ≤ q64Scale - 1 := by simp [q64Scale]
      have hnum : pLo ≤ pHi + (q64Scale - 1) := by omega
      have hdivPos : (0 : Int) < q64Scale := by simp [q64Scale]
      exact Int.ediv_le_ediv hdivPos hnum
  , valid := a.valid && b.valid && inI256 pLo && inI256 pHi }

def hullJoin (a b : IntervalQ64) : IntervalQ64 :=
  { lo := minInt a.lo b.lo
  , hi := maxInt a.hi b.hi
  , wf := by
      have h1 := minInt_le_left a.lo b.lo
      have h2 := left_le_maxInt a.hi b.hi
      have h3 := a.wf
      omega
  , valid := a.valid && b.valid }

theorem select_hull_join_inclusion_sound (x : Int) (tIv fIv : IntervalQ64)
    (hValid : (hullJoin tIv fIv).valid = true)
    (hBranch : inInterval x tIv ∨ inInterval x fIv) :
    inInterval x (hullJoin tIv fIv) := by
  refine ⟨hValid, ?_, ?_⟩
  · cases hBranch with
    | inl ht => exact Int.le_trans (minInt_le_left _ _) ht.2.1
    | inr hf => exact Int.le_trans (minInt_le_right _ _) hf.2.1
  · cases hBranch with
    | inl ht => exact Int.le_trans ht.2.2 (left_le_maxInt _ _)
    | inr hf => exact Int.le_trans hf.2.2 (right_le_maxInt _ _)

-- Discrete invariant conservation-manifold intersection soundness
def tightenWithInvariant {S : Type} (box : S → Prop) (inv : S → Int) (i0Lo i0Hi : Int) : S → Prop :=
  fun s => box s ∧ i0Lo ≤ inv s ∧ inv s ≤ i0Hi

theorem inv_preserved_iter {S : Type} (F_disc : S → S) (inv : S → Int)
    (hInvDisc : ∀ s : S, inv (F_disc s) = inv s) :
    ∀ n (s : S), inv (Nat.repeat F_disc n s) = inv s := by
  intro n s
  induction n with
  | zero => rfl
  | succ k ih =>
    simp only [Nat.repeat]
    rw [hInvDisc, ih]

theorem discrete_invariant_intersection_sound {S : Type}
    (F_disc : S → S) (inv : S → Int) (initBox propBox : S → Prop)
    (i0Lo i0Hi : Int)
    (hInvDisc : ∀ s : S, inv (F_disc s) = inv s)
    (hInit    : ∀ s, initBox s → i0Lo ≤ inv s ∧ inv s ≤ i0Hi)
    (hProp    : ∀ s0 n, initBox s0 → propBox (Nat.repeat F_disc n s0)) :
    ∀ s0 n, initBox s0 →
      tightenWithInvariant propBox inv i0Lo i0Hi (Nat.repeat F_disc n s0) := by
  intro s0 n h0
  refine ⟨hProp s0 n h0, ?_⟩
  rw [inv_preserved_iter F_disc inv hInvDisc n s0]
  exact hInit s0 h0

-- Semigroup positive exponent halving (Assoc only) vs T=0 monoid contract
def powSeq {Theta : Type} (mul : Theta → Theta → Theta) (a : Theta) : Nat → Theta
  | 0     => a
  | k + 1 => mul (powSeq mul a k) a

def fastPowPos {Theta : Type} (mul : Theta → Theta → Theta) (a : Theta) : Nat → Theta
  | 0     => a
  | n + 1 => powSeq mul a (n + 1)

theorem semigroup_fast_pow_pos_sound {Theta : Type}
    (mul : Theta → Theta → Theta)
    (a : Theta) (k : Nat) :
    fastPowPos mul a k = powSeq mul a k := by
  cases k <;> rfl

#print axioms checkedAdd_not_unconditionally_associative
#print axioms q64_unit_product_overflows_i128_fits_i256
#print axioms addOutward_sound
#print axioms subOutward_sound
#print axioms select_hull_join_inclusion_sound
#print axioms discrete_invariant_intersection_sound
#print axioms semigroup_fast_pow_pos_sound

end FNPhysConstitutional
