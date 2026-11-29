
/-
  FN-PhysX v2.1 Exp2 Constitutional Numerical & Semigroup Semantics (Bare Lean 4.36.0)
  0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNPhysConstitutional

def i128Max : Int := (2 ^ 127 : Int) - 1
def i128Min : Int := -(2 ^ 127 : Int)
def q64Scale : Int := (2 ^ 64 : Int)
def base64 : Nat := 2 ^ 64

def inI128 (x : Int) : Bool := decide (i128Min ≤ x ∧ x ≤ i128Max)

def checkedAdd (a b : Int) : Option Int :=
  let s := a + b
  if inI128 s then some s else none

theorem checkedAdd_not_unconditionally_associative :
    let a : Int := i128Max
    let b : Int := 1
    let c : Int := -1
    (do let ab ← checkedAdd a b; checkedAdd ab c) ≠
    (do let bc ← checkedAdd b c; checkedAdd a bc) := by
  decide

structure Limbs2 where
  l0 : Nat
  l1 : Nat
  deriving DecidableEq, Repr

structure Limbs4 where
  l0 : Nat
  l1 : Nat
  l2 : Nat
  l3 : Nat
  deriving DecidableEq, Repr

def val2 (a : Limbs2) : Nat := a.l0 + base64 * a.l1
def val4 (x : Limbs4) : Nat :=
  x.l0 + base64 * x.l1 + base64 * base64 * x.l2 + base64 * base64 * base64 * x.l3

def mulLimbs4 (a b : Limbs2) : Limbs4 :=
  let p00 := a.l0 * b.l0
  let p01 := a.l0 * b.l1
  let p10 := a.l1 * b.l0
  let p11 := a.l1 * b.l1
  let col1 := p00 / base64 + (p01 % base64) + (p10 % base64)
  let col2 := col1 / base64 + (p01 / base64) + (p10 / base64) + (p11 % base64)
  let col3 := col2 / base64 + (p11 / base64)
  { l0 := p00 % base64, l1 := col1 % base64, l2 := col2 % base64, l3 := col3 }

private theorem mod_add_mul_div (x b : Nat) : x % b + b * (x / b) = x := by
  rw [Nat.add_comm]
  exact Nat.div_add_mod x b

theorem val4_mulLimbs4_eq_mul (a b : Limbs2) :
    val4 (mulLimbs4 a b) = val2 a * val2 b := by
  simp only [mulLimbs4, val4, val2]
  have hcol2 :
      base64 * base64 *
          (((a.l0 * b.l0 / base64 + a.l0 * b.l1 % base64 + a.l1 * b.l0 % base64) / base64 +
              a.l0 * b.l1 / base64 + a.l1 * b.l0 / base64 + a.l1 * b.l1 % base64) % base64) +
        base64 * base64 * base64 *
          (((a.l0 * b.l0 / base64 + a.l0 * b.l1 % base64 + a.l1 * b.l0 % base64) / base64 +
              a.l0 * b.l1 / base64 + a.l1 * b.l0 / base64 + a.l1 * b.l1 % base64) / base64 +
            a.l1 * b.l1 / base64) =
      base64 * base64 *
          ((a.l0 * b.l0 / base64 + a.l0 * b.l1 % base64 + a.l1 * b.l0 % base64) / base64 +
            a.l0 * b.l1 / base64 + a.l1 * b.l0 / base64 + a.l1 * b.l1 % base64) +
        base64 * base64 * base64 * (a.l1 * b.l1 / base64) := by
    rw [Nat.mul_add (base64 * base64 * base64), ← Nat.add_assoc, Nat.mul_assoc (base64 * base64) base64,
        ← Nat.mul_add (base64 * base64), mod_add_mul_div]
  have hcol1 :
      base64 * ((a.l0 * b.l0 / base64 + a.l0 * b.l1 % base64 + a.l1 * b.l0 % base64) % base64) +
        base64 * base64 * ((a.l0 * b.l0 / base64 + a.l0 * b.l1 % base64 + a.l1 * b.l0 % base64) / base64) =
      base64 * (a.l0 * b.l0 / base64 + a.l0 * b.l1 % base64 + a.l1 * b.l0 % base64) := by
    rw [Nat.mul_assoc base64 base64, ← Nat.mul_add base64, mod_add_mul_div]
  have hrhs : (a.l0 + base64 * a.l1) * (b.l0 + base64 * b.l1) =
      a.l0 * b.l0 + base64 * (a.l0 * b.l1 + a.l1 * b.l0) + base64 * base64 * (a.l1 * b.l1) := by
    simp only [Nat.add_mul, Nat.mul_add]
    have s1 : (base64 * a.l1) * b.l0 = base64 * (a.l1 * b.l0) := Nat.mul_assoc _ _ _
    have s2 : a.l0 * (base64 * b.l1) = base64 * (a.l0 * b.l1) := Nat.mul_left_comm _ _ _
    have s3 : (base64 * a.l1) * (base64 * b.l1) = base64 * base64 * (a.l1 * b.l1) := by
      rw [Nat.mul_assoc, Nat.mul_left_comm a.l1 base64 b.l1, ← Nat.mul_assoc]
    rw [s1, s2, s3]
    omega
  rw [hrhs]
  have h00 := mod_add_mul_div (a.l0 * b.l0) base64
  have h01 := mod_add_mul_div (a.l0 * b.l1) base64
  have h10 := mod_add_mul_div (a.l1 * b.l0) base64
  have h11 := mod_add_mul_div (a.l1 * b.l1) base64
  rw [Nat.add_assoc (a.l0 * b.l0 % base64 + base64 * _), hcol2]
  simp only [Nat.mul_add]
  have e1 : base64 * base64 * (a.l1 * b.l1 % base64) + base64 * base64 * base64 * (a.l1 * b.l1 / base64) =
      base64 * base64 * (a.l1 * b.l1) := by
    rw [Nat.mul_assoc (base64 * base64) base64, ← Nat.mul_add (base64 * base64), h11]
  have e2 : base64 * (a.l0 * b.l1 % base64) + base64 * base64 * (a.l0 * b.l1 / base64) =
      base64 * (a.l0 * b.l1) := by
    rw [Nat.mul_assoc base64 base64, ← Nat.mul_add base64, h01]
  have e3 : base64 * (a.l1 * b.l0 % base64) + base64 * base64 * (a.l1 * b.l0 / base64) =
      base64 * (a.l1 * b.l0) := by
    rw [Nat.mul_assoc base64 base64, ← Nat.mul_add base64, h10]
  have e4 : a.l0 * b.l0 % base64 + base64 * (a.l0 * b.l0 / base64) = a.l0 * b.l0 := h00
  have hsub := hcol1
  simp only [Nat.mul_add] at hsub
  omega

private theorem val2_lt_b2 (a : Limbs2) (h0 : a.l0 < base64) (h1 : a.l1 < base64) :
    val2 a < base64 * base64 := by
  simp only [val2]
  have h1le : a.l1 + 1 ≤ base64 := h1
  have hm : base64 * (a.l1 + 1) ≤ base64 * base64 := Nat.mul_le_mul_left base64 h1le
  rw [Nat.mul_add, Nat.mul_one] at hm
  omega

theorem mulLimbs4_limbs_bounded (a b : Limbs2)
    (ha0 : a.l0 < base64) (ha1 : a.l1 < base64)
    (hb0 : b.l0 < base64) (hb1 : b.l1 < base64) :
    let r := mulLimbs4 a b
    r.l0 < base64 ∧ r.l1 < base64 ∧ r.l2 < base64 ∧ r.l3 < base64 := by
  have hbpos : 0 < base64 := by decide
  have hm := val4_mulLimbs4_eq_mul a b
  have ha := val2_lt_b2 a ha0 ha1
  have hb := val2_lt_b2 b hb0 hb1
  have hsub : val2 a ≤ base64 * base64 - 1 := by omega
  have hp1 : val2 a * val2 b ≤ (base64 * base64 - 1) * val2 b := Nat.mul_le_mul_right _ hsub
  have hp2 : (base64 * base64 - 1) * val2 b < (base64 * base64) * (base64 * base64) := by
    have hp_pos : 0 < base64 * base64 - 1 := by decide
    have hlt1 : (base64 * base64 - 1) * val2 b < (base64 * base64 - 1) * (base64 * base64) :=
      Nat.mul_lt_mul_of_pos_left hb hp_pos
    have hlt2 : (base64 * base64 - 1) * (base64 * base64) ≤ (base64 * base64) * (base64 * base64) :=
      Nat.mul_le_mul_right _ (Nat.sub_le _ 1)
    exact Nat.lt_of_lt_of_le hlt1 hlt2
  have hassoc : base64 * base64 * (base64 * base64) = base64 * base64 * base64 * base64 := by
    rw [← Nat.mul_assoc]
  have hp : val2 a * val2 b < base64 * base64 * base64 * base64 := by omega
  dsimp only
  refine ⟨Nat.mod_lt _ hbpos, Nat.mod_lt _ hbpos, Nat.mod_lt _ hbpos, ?_⟩
  by_cases hge : (mulLimbs4 a b).l3 < base64
  · exact hge
  · have hnot : base64 ≤ (mulLimbs4 a b).l3 := Nat.le_of_not_lt hge
    have hbig : base64 * base64 * base64 * base64 ≤ val4 (mulLimbs4 a b) := by
      simp only [val4]
      have : base64 * base64 * base64 * base64 ≤ base64 * base64 * base64 * (mulLimbs4 a b).l3 :=
        Nat.mul_le_mul_left _ hnot
      omega
    omega

theorem q64_unit_product_overflows_i128_fits_i256 :
    i128Max < q64Scale * q64Scale ∧ q64Scale * q64Scale < (2 ^ 255 : Int) := by
  decide

structure IntervalQ64 where
  lo : Int
  hi : Int
  deriving DecidableEq, Repr

def inIv (x : Int) (iv : IntervalQ64) : Prop := iv.lo ≤ x ∧ x ≤ iv.hi

def addOutward (a b : IntervalQ64) : IntervalQ64 :=
  { lo := a.lo + b.lo, hi := a.hi + b.hi }

def subOutward (a b : IntervalQ64) : IntervalQ64 :=
  { lo := a.lo - b.hi, hi := a.hi - b.lo }

theorem addOutward_sound {a b : IntervalQ64} {x y : Int}
    (hx : inIv x a) (hy : inIv y b) : inIv (x + y) (addOutward a b) :=
  ⟨Int.add_le_add hx.1 hy.1, Int.add_le_add hx.2 hy.2⟩

theorem subOutward_sound {a b : IntervalQ64} {x y : Int}
    (hx : inIv x a) (hy : inIv y b) : inIv (x - y) (subOutward a b) :=
  ⟨Int.sub_le_sub hx.1 hy.2, Int.sub_le_sub hx.2 hy.1⟩

def hullJoin (a b : IntervalQ64) : IntervalQ64 :=
  { lo := min a.lo b.lo, hi := max a.hi b.hi }

theorem select_hull_join_inclusion_sound (cond : Bool) (a b : IntervalQ64) (x : Int)
    (hBranch : (cond = true ∧ inIv x a) ∨ (cond = false ∧ inIv x b)) :
    inIv x (hullJoin a b) := by
  rcases hBranch with ⟨_, ha⟩ | ⟨_, hb⟩
  · exact ⟨Int.le_trans (Int.min_le_left _ _) ha.1, Int.le_trans ha.2 (Int.le_max_left _ _)⟩
  · exact ⟨Int.le_trans (Int.min_le_right _ _) hb.1, Int.le_trans hb.2 (Int.le_max_right _ _)⟩

def shr64Floor (p : Int) : Int := Int.ediv p q64Scale
def shr64Ceil  (p : Int) : Int := Int.ediv (p + q64Scale - 1) q64Scale

theorem shr64_floor_ceil_sound (p : Int) :
    shr64Floor p * q64Scale ≤ p ∧ p ≤ shr64Ceil p * q64Scale := by
  have hpos : (0 : Int) < q64Scale := by decide
  have hne : q64Scale ≠ 0 := by decide
  have hdm1 : q64Scale * p.ediv q64Scale + p.emod q64Scale = p := Int.mul_ediv_add_emod p q64Scale
  have hmod1 : 0 ≤ p.emod q64Scale := Int.emod_nonneg p hne
  have hfl : shr64Floor p * q64Scale ≤ p := by
    simp only [shr64Floor]
    rw [Int.mul_comm]
    omega
  have hdm2 : q64Scale * (p + q64Scale - 1).ediv q64Scale + (p + q64Scale - 1).emod q64Scale = p + q64Scale - 1 :=
    Int.mul_ediv_add_emod (p + q64Scale - 1) q64Scale
  have hmod2 : (p + q64Scale - 1).emod q64Scale < q64Scale := Int.emod_lt_of_pos _ hpos
  have hcl : p ≤ shr64Ceil p * q64Scale := by
    simp only [shr64Ceil]
    rw [Int.mul_comm]
    omega
  exact ⟨hfl, hcl⟩

private theorem mul_in_interval_corners (al ah bl bh x y : Int)
    (hx : al ≤ x ∧ x ≤ ah) (hy : bl ≤ y ∧ y ≤ bh) :
    min (min (al * bl) (al * bh)) (min (ah * bl) (ah * bh)) ≤ x * y ∧
    x * y ≤ max (max (al * bl) (al * bh)) (max (ah * bl) (ah * bh)) := by
  have step_y : ∀ c : Int, min (c * bl) (c * bh) ≤ c * y ∧ c * y ≤ max (c * bl) (c * bh) := by
    intro c
    by_cases hc : 0 ≤ c
    · have l1 : c * bl ≤ c * y := Int.mul_le_mul_of_nonneg_left hy.1 hc
      have l2 : c * y ≤ c * bh := Int.mul_le_mul_of_nonneg_left hy.2 hc
      exact ⟨Int.le_trans (Int.min_le_left _ _) l1, Int.le_trans l2 (Int.le_max_right _ _)⟩
    · have hc' : c ≤ 0 := by omega
      have l1 : c * bh ≤ c * y := Int.mul_le_mul_of_nonpos_left hc' hy.2
      have l2 : c * y ≤ c * bl := Int.mul_le_mul_of_nonpos_left hc' hy.1
      exact ⟨Int.le_trans (Int.min_le_right _ _) l1, Int.le_trans l2 (Int.le_max_left _ _)⟩
  have hx_bound : min (al * y) (ah * y) ≤ x * y ∧ x * y ≤ max (al * y) (ah * y) := by
    by_cases hy0 : 0 ≤ y
    · have l1 : al * y ≤ x * y := Int.mul_le_mul_of_nonneg_right hx.1 hy0
      have l2 : x * y ≤ ah * y := Int.mul_le_mul_of_nonneg_right hx.2 hy0
      exact ⟨Int.le_trans (Int.min_le_left _ _) l1, Int.le_trans l2 (Int.le_max_right _ _)⟩
    · have hy' : y ≤ 0 := by omega
      have l1 : ah * y ≤ x * y := Int.mul_le_mul_of_nonpos_right hx.2 hy'
      have l2 : x * y ≤ al * y := Int.mul_le_mul_of_nonpos_right hx.1 hy'
      exact ⟨Int.le_trans (Int.min_le_right _ _) l1, Int.le_trans l2 (Int.le_max_left _ _)⟩
  have h1 := step_y al
  have h2 := step_y ah
  constructor
  · have m1 : min (min (al * bl) (al * bh)) (min (ah * bl) (ah * bh)) ≤ min (al * y) (ah * y) := by omega
    exact Int.le_trans m1 hx_bound.1
  · have m2 : max (al * y) (ah * y) ≤ max (max (al * bl) (al * bh)) (max (ah * bl) (ah * bh)) := by omega
    exact Int.le_trans hx_bound.2 m2

def mulOutward (a b : IntervalQ64) : IntervalQ64 :=
  let pMin := min (min (a.lo * b.lo) (a.lo * b.hi)) (min (a.hi * b.lo) (a.hi * b.hi))
  let pMax := max (max (a.lo * b.lo) (a.lo * b.hi)) (max (a.hi * b.lo) (a.hi * b.hi))
  { lo := shr64Floor pMin, hi := shr64Ceil pMax }

theorem mulOutward_sound (a b : IntervalQ64) (x y : Int)
    (hx : inIv x a) (hy : inIv y b) :
    let r := mulOutward a b
    r.lo * q64Scale ≤ x * y ∧ x * y ≤ r.hi * q64Scale := by
  have hc := mul_in_interval_corners a.lo a.hi b.lo b.hi x y hx hy
  have hf := shr64_floor_ceil_sound (min (min (a.lo * b.lo) (a.lo * b.hi)) (min (a.hi * b.lo) (a.hi * b.hi)))
  have hce := shr64_floor_ceil_sound (max (max (a.lo * b.lo) (a.lo * b.hi)) (max (a.hi * b.lo) (a.hi * b.hi)))
  exact ⟨Int.le_trans hf.1 hc.1, Int.le_trans hc.2 hce.2⟩

inductive IvAst where
  | lit      : Int → IvAst
  | var      : Nat → IvAst
  | add      : IvAst → IvAst → IvAst
  | sub      : IvAst → IvAst → IvAst
  | ltSelect : IvAst → IvAst → IvAst → IvAst → IvAst
  deriving DecidableEq, Repr

def evalExactAst (env : Nat → Int) : Nat → IvAst → Option Int
  | 0, _ => none
  | _ + 1, .lit c => some c
  | _ + 1, .var k => some (env k)
  | f + 1, .add a b => do let va ← evalExactAst env f a; let vb ← evalExactAst env f b; some (va + vb)
  | f + 1, .sub a b => do let va ← evalExactAst env f a; let vb ← evalExactAst env f b; some (va - vb)
  | f + 1, .ltSelect x y t e => do
      let vx ← evalExactAst env f x
      let vy ← evalExactAst env f y
      if vx < vy then evalExactAst env f t else evalExactAst env f e

def evalIntervalAst (env : Nat → IntervalQ64) : Nat → IvAst → Option IntervalQ64
  | 0, _ => none
  | _ + 1, .lit c => some { lo := c, hi := c }
  | _ + 1, .var k => some (env k)
  | f + 1, .add a b => do let ia ← evalIntervalAst env f a; let ib ← evalIntervalAst env f b; some (addOutward ia ib)
  | f + 1, .sub a b => do let ia ← evalIntervalAst env f a; let ib ← evalIntervalAst env f b; some (subOutward ia ib)
  | f + 1, .ltSelect x y t e => do
      let ix ← evalIntervalAst env f x
      let iy ← evalIntervalAst env f y
      if ix.hi < iy.lo then evalIntervalAst env f t
      else if iy.hi ≤ ix.lo then evalIntervalAst env f e
      else do
        let it ← evalIntervalAst env f t
        let ie ← evalIntervalAst env f e
        some (hullJoin it ie)

theorem evalIntervalAst_sound (envX : Nat → Int) (envI : Nat → IntervalQ64)
    (hEnv : ∀ k, inIv (envX k) (envI k)) (fuel : Nat) (ast : IvAst) (vx : Int) (iv : IntervalQ64)
    (hx : evalExactAst envX fuel ast = some vx)
    (hi : evalIntervalAst envI fuel ast = some iv) :
    inIv vx iv := by
  induction fuel generalizing ast vx iv with
  | zero => simp [evalExactAst] at hx
  | succ f ih =>
    cases ast with
    | lit c =>
      simp [evalExactAst] at hx; subst hx
      simp [evalIntervalAst] at hi; subst hi
      exact ⟨Int.le_refl _, Int.le_refl _⟩
    | var k =>
      simp [evalExactAst] at hx; subst hx
      simp [evalIntervalAst] at hi; subst hi
      exact hEnv k
    | add a b =>
      simp only [evalExactAst, Bind.bind, Option.bind] at hx
      simp only [evalIntervalAst, Bind.bind, Option.bind] at hi
      cases haX : evalExactAst envX f a <;> rw [haX] at hx <;> try contradiction
      cases hbX : evalExactAst envX f b <;> rw [hbX] at hx <;> try contradiction
      cases haI : evalIntervalAst envI f a <;> rw [haI] at hi <;> try contradiction
      cases hbI : evalIntervalAst envI f b <;> rw [hbI] at hi <;> try contradiction
      simp at hx hi; subst hx; subst hi
      exact addOutward_sound (ih _ _ _ haX haI) (ih _ _ _ hbX hbI)
    | sub a b =>
      simp only [evalExactAst, Bind.bind, Option.bind] at hx
      simp only [evalIntervalAst, Bind.bind, Option.bind] at hi
      cases haX : evalExactAst envX f a <;> rw [haX] at hx <;> try contradiction
      cases hbX : evalExactAst envX f b <;> rw [hbX] at hx <;> try contradiction
      cases haI : evalIntervalAst envI f a <;> rw [haI] at hi <;> try contradiction
      cases hbI : evalIntervalAst envI f b <;> rw [hbI] at hi <;> try contradiction
      simp at hx hi; subst hx; subst hi
      exact subOutward_sound (ih _ _ _ haX haI) (ih _ _ _ hbX hbI)
    | ltSelect x y t e =>
      simp only [evalExactAst, Bind.bind, Option.bind] at hx
      simp only [evalIntervalAst, Bind.bind, Option.bind] at hi
      cases hxX : evalExactAst envX f x <;> rw [hxX] at hx <;> try contradiction
      cases hyX : evalExactAst envX f y <;> rw [hyX] at hx <;> try contradiction
      cases hxI : evalIntervalAst envI f x <;> rw [hxI] at hi <;> try contradiction
      cases hyI : evalIntervalAst envI f y <;> rw [hyI] at hi <;> try contradiction
      dsimp only at hx hi
      rename_i ex ey ix iy
      rcases ih _ _ _ hxX hxI with ⟨bx1, bx2⟩
      rcases ih _ _ _ hyX hyI with ⟨by1, by2⟩
      by_cases hDefT : ix.hi < iy.lo
      · have hxy : ex < ey := by omega
        simp [hxy] at hx
        simp [hDefT] at hi
        exact ih _ _ _ hx hi
      · by_cases hDefF : iy.hi ≤ ix.lo
        · have hxy : ¬ (ex < ey) := by omega
          simp [hxy] at hx
          simp [hDefT, hDefF] at hi
          exact ih _ _ _ hx hi
        · simp [hDefT, hDefF] at hi
          cases htI : evalIntervalAst envI f t <;> rw [htI] at hi <;> try contradiction
          cases heI : evalIntervalAst envI f e <;> rw [heI] at hi <;> try contradiction
          simp at hi; subst hi
          by_cases hxy : ex < ey
          · simp [hxy] at hx
            exact select_hull_join_inclusion_sound true _ _ vx (Or.inl ⟨rfl, ih _ _ _ hx htI⟩)
          · simp [hxy] at hx
            exact select_hull_join_inclusion_sound false _ _ vx (Or.inr ⟨rfl, ih _ _ _ hx heI⟩)

theorem rot345_preserves_radius_sq (x y : Int) :
    (3 * x - 4 * y) * (3 * x - 4 * y) + (4 * x + 3 * y) * (4 * x + 3 * y) = 25 * (x * x + y * y) := by
  have p1 : (3 * x) * (3 * x) = 9 * (x * x) := by
    rw [Int.mul_assoc, Int.mul_left_comm x 3 x, ← Int.mul_assoc]; simp
  have p2 : (3 * x) * (4 * y) = 12 * (x * y) := by
    rw [Int.mul_assoc, Int.mul_left_comm x 4 y, ← Int.mul_assoc]; simp
  have p3 : (4 * y) * (3 * x) = 12 * (x * y) := by
    rw [Int.mul_assoc, Int.mul_left_comm y 3 x, ← Int.mul_assoc, Int.mul_comm y x]; simp
  have p4 : (4 * y) * (4 * y) = 16 * (y * y) := by
    rw [Int.mul_assoc, Int.mul_left_comm y 4 y, ← Int.mul_assoc]; simp
  have p5 : (4 * x) * (4 * x) = 16 * (x * x) := by
    rw [Int.mul_assoc, Int.mul_left_comm x 4 x, ← Int.mul_assoc]; simp
  have p6 : (3 * y) * (3 * y) = 9 * (y * y) := by
    rw [Int.mul_assoc, Int.mul_left_comm y 3 y, ← Int.mul_assoc]; simp
  have p2b : (4 * x) * (3 * y) = 12 * (x * y) := by
    rw [Int.mul_assoc, Int.mul_left_comm x 3 y, ← Int.mul_assoc]; simp
  have p3b : (3 * y) * (4 * x) = 12 * (x * y) := by
    rw [Int.mul_assoc, Int.mul_left_comm y 4 x, ← Int.mul_assoc, Int.mul_comm y x]; simp
  simp only [Int.sub_mul, Int.mul_sub, Int.add_mul, Int.mul_add]
  rw [p1, p2, p3, p4, p5, p2b, p3b, p6]
  omega

def tightenWithInvariant {S : Type} (propBox : S → Prop) (inv : S → Int) (i0Lo i0Hi : Int) (s : S) : Prop :=
  propBox s ∧ i0Lo ≤ inv s ∧ inv s ≤ i0Hi

theorem inv_preserved_iter {S : Type} (F_disc : S → S) (inv : S → Int)
    (hInv : ∀ s, inv (F_disc s) = inv s) (n : Nat) (s : S) :
    inv (Nat.repeat F_disc n s) = inv s := by
  induction n with
  | zero => rfl
  | succ k ih =>
    simp only [Nat.repeat]
    rw [hInv, ih]

theorem discrete_invariant_intersection_sound {S : Type}
    (F_disc : S → S) (inv : S → Int) (initBox propBox : S → Prop) (i0Lo i0Hi : Int)
    (hInvDisc : ∀ s, inv (F_disc s) = inv s)
    (hInit    : ∀ s0, initBox s0 → i0Lo ≤ inv s0 ∧ inv s0 ≤ i0Hi)
    (hProp    : ∀ s0 n, initBox s0 → propBox (Nat.repeat F_disc n s0)) :
    ∀ s0 n, initBox s0 →
      tightenWithInvariant propBox inv i0Lo i0Hi (Nat.repeat F_disc n s0) := by
  intro s0 n h0
  refine ⟨hProp s0 n h0, ?_⟩
  rw [inv_preserved_iter F_disc inv hInvDisc n s0]
  exact hInit s0 h0

def powSucc {Theta : Type} (mul : Theta → Theta → Theta) (a : Theta) : Nat → Theta
  | 0     => a
  | k + 1 => mul a (powSucc mul a k)

def fastPowSuccFuel {Theta : Type} (mul : Theta → Theta → Theta) : Nat → Theta → Nat → Theta
  | 0,     a, _ => a
  | _ + 1, a, 0 => a
  | f + 1, a, k + 1 =>
      if (k + 2) % 2 = 0 then
        fastPowSuccFuel mul f (mul a a) ((k + 2) / 2 - 1)
      else
        mul a (fastPowSuccFuel mul f (mul a a) ((k + 2) / 2 - 1))

def fastPowSucc {Theta : Type} (mul : Theta → Theta → Theta) (a : Theta) (e : Nat) : Theta :=
  fastPowSuccFuel mul e a e

def impBool (x y : Bool) : Bool := (!x) || y

theorem powSucc_sq {Theta : Type} (mul : Theta → Theta → Theta)
    (hAssoc : ∀ x y z, mul (mul x y) z = mul x (mul y z))
    (a : Theta) (m : Nat) :
    powSucc mul (mul a a) m = powSucc mul a (2 * m + 1) := by
  induction m with
  | zero => simp [powSucc]
  | succ k ih =>
    have hs : 2 * (k + 1) + 1 = (2 * k + 1) + 2 := by omega
    rw [hs]
    have hlhs : powSucc mul (mul a a) (k + 1) = mul (mul a a) (powSucc mul (mul a a) k) := rfl
    have hrhs : powSucc mul a ((2 * k + 1) + 2) = mul a (mul a (powSucc mul a (2 * k + 1))) := rfl
    rw [hlhs, hrhs, ih, hAssoc]

theorem fastPowSuccFuel_eq_powSucc {Theta : Type} (mul : Theta → Theta → Theta)
    (hAssoc : ∀ x y z, mul (mul x y) z = mul x (mul y z))
    (fuel e : Nat) (hf : e ≤ fuel) (a : Theta) :
    fastPowSuccFuel mul fuel a e = powSucc mul a e := by
  induction fuel generalizing e a with
  | zero =>
    have he : e = 0 := by omega
    subst he
    rfl
  | succ f ih =>
    cases e with
    | zero => rfl
    | succ k =>
      simp only [fastPowSuccFuel]
      have hqb : (k + 2) / 2 - 1 ≤ f := by omega
      rw [ih ((k + 2) / 2 - 1) hqb (mul a a)]
      rw [powSucc_sq mul hAssoc a ((k + 2) / 2 - 1)]
      by_cases hev : (k + 2) % 2 = 0
      · simp only [hev, ↓reduceIte]
        have heq : 2 * ((k + 2) / 2 - 1) + 1 = k + 1 := by omega
        rw [heq]
      · simp only [hev, ↓reduceIte]
        have heq : 2 * ((k + 2) / 2 - 1) + 1 + 1 = k + 1 := by omega
        rw [← heq]
        rfl

theorem fastPowSucc_eq_powSucc {Theta : Type} (mul : Theta → Theta → Theta)
    (hAssoc : ∀ x y z, mul (mul x y) z = mul x (mul y z))
    (a : Theta) (e : Nat) :
    fastPowSucc mul a e = powSucc mul a e :=
  fastPowSuccFuel_eq_powSucc mul hAssoc e e (Nat.le_refl e) a

def powLeftSucc {Theta : Type} (mul : Theta → Theta → Theta) (a : Theta) : Nat → Theta
  | 0     => a
  | k + 1 => mul (powLeftSucc mul a k) a

theorem fastPow_diverges_without_assoc_bool :
    fastPowSucc impBool false 2 ≠ powLeftSucc impBool false 2 := by
  decide

theorem fastPow_diverges_without_assoc_int_sub :
    fastPowSucc (fun x y : Int => x - y) 1 3 ≠ powLeftSucc (fun x y : Int => x - y) 1 3 := by
  decide


def sumUpToNat : Nat → Nat
  | 0 => 0
  | k + 1 => sumUpToNat k + (k + 1)

theorem sumUpToNat_twice (k : Nat) : 2 * sumUpToNat k = k * (k + 1) := by
  induction k with
  | zero => rfl
  | succ m ih =>
    simp only [sumUpToNat, Nat.mul_add]
    rw [ih]
    simp only [Nat.mul_add, Nat.add_mul, Nat.mul_one, Nat.one_mul]
    omega

theorem closedTriangularSum_safe_and_exact (n : Nat) (hn : n ≤ 1000000000) :
    let ni : Int := (n : Int)
    inI128 (ni * (ni + 1)) = true ∧ ((2 * sumUpToNat n : Nat) : Int) = ni * (ni + 1) := by
  have h1 : ((2 * sumUpToNat n : Nat) : Int) = (n : Int) * ((n : Int) + 1) := by
    rw [sumUpToNat_twice n]
    simp [Int.natCast_mul, Int.natCast_add]
  have hnn : (0 : Int) ≤ (n : Int) := Int.natCast_nonneg n
  have h10 : (n : Int) ≤ 1000000000 := Int.ofNat_le.mpr hn
  have h11 : (n : Int) + 1 ≤ 1000000001 := by omega
  have hnn1 : (0 : Int) ≤ (n : Int) + 1 := by omega
  have hprod_nn : 0 ≤ (n : Int) * ((n : Int) + 1) := Int.mul_nonneg hnn hnn1
  have hprod_ub : (n : Int) * ((n : Int) + 1) ≤ 1000000000 * 1000000001 :=
    Int.mul_le_mul h10 h11 hnn1 (by decide)
  have hlo : i128Min ≤ (n : Int) * ((n : Int) + 1) := by
    have : i128Min ≤ 0 := by decide
    exact Int.le_trans this hprod_nn
  have hhi : (n : Int) * ((n : Int) + 1) ≤ i128Max := by
    have : (1000000000 * 1000000001 : Int) ≤ i128Max := by decide
    exact Int.le_trans hprod_ub this
  refine ⟨by simp [inI128, hlo, hhi], h1⟩

theorem modAdd_comm_assoc_bounded (m a b c : Int) (hm : 0 < m) :
    0 ≤ (a + b) % m ∧ (a + b) % m < m ∧
    (a + b) % m = (b + a) % m ∧
    ((a + b) % m + c) % m = (a + (b + c) % m) % m := by
  have hne : m ≠ 0 := by omega
  refine ⟨Int.emod_nonneg _ hne, Int.emod_lt_of_pos _ hm, by rw [Int.add_comm], ?_⟩
  rw [Int.emod_add_emod, Int.add_emod_emod, Int.add_assoc]


end FNPhysConstitutional

-- Held-Out Independent Referee Specifications for exp2 (Phys-Math-Phys)
-- Pure Bare Lean 4.36.0 (0 imports, 0 sorry, independent of constitutional proof scripts)

namespace FNRefereePhysSpecs

def specTriangularSum : Nat → Int
  | 0 => 0
  | k + 1 => specTriangularSum k + ((k : Int) + 1)

theorem specTriangularSum_nonneg (k : Nat) : 0 ≤ specTriangularSum k := by
  induction k with
  | zero => decide
  | succ m ih => simp only [specTriangularSum]; omega

theorem two_mul_specTriangularSum (k : Nat) : 2 * specTriangularSum k = (k : Int) * ((k : Int) + 1) := by
  induction k with
  | zero => rfl
  | succ m ih =>
    simp only [specTriangularSum]
    have hc : ((m + 1 : Nat) : Int) = (m : Int) + 1 := by omega
    rw [hc]
    have h1 : ((m : Int) + 1) * ((m : Int) + 1 + 1) =
        ((m : Int) + 1) * ((m : Int) + 1) + ((m : Int) + 1) * 1 := Int.mul_add _ _ _
    have h2 : ((m : Int) + 1) * ((m : Int) + 1) =
        (m : Int) * ((m : Int) + 1) + 1 * ((m : Int) + 1) := Int.add_mul _ _ _
    omega

theorem specTriangularSum_eq_closed (k : Nat) :
    specTriangularSum k = ((k * (k + 1) / 2 : Nat) : Int) := by
  have h2 := two_mul_specTriangularSum k
  have hcast : (k : Int) * ((k : Int) + 1) = ((k * (k + 1) : Nat) : Int) := by
    simp [Int.natCast_mul, Int.natCast_add]
  have hmul_div : 2 * ((k * (k + 1) / 2 : Nat) : Int) = ((k * (k + 1) : Nat) : Int) := by
    have hev : (k * (k + 1)) % 2 = 0 := by
      rcases Nat.mod_two_eq_zero_or_one k with hk | hk
      · simp [Nat.mul_mod, hk]
      · simp [Nat.mul_mod, Nat.add_mod, hk]
    have hnat : 2 * (k * (k + 1) / 2) = k * (k + 1) := by omega
    omega
  omega

def specMod7Add (a b : Int) : Int := (a + b) % 7
def specMod11Add (a b : Int) : Int := (a + b) % 11
def specMod13Add (a b : Int) : Int := (a + b) % 13

def specRot345 (x y : Int) : Int × Int :=
  (3 * x - 4 * y, 4 * x + 3 * y)

end FNRefereePhysSpecs

namespace FNColdLiveVerify

inductive LiveOp where
  | lit | var | arrLoad | alu2 | tuple | proj | letBind | select | forRange | whileLoop | callOrgan
  deriving Repr, DecidableEq

def opKind (op : Nat) : LiveOp :=
  match op with
  | 0 => .lit
  | 1 => .var
  | 2 => .arrLoad
  | 3 => .alu2
  | 4 => .tuple
  | 5 => .proj
  | 6 => .letBind
  | 7 => .select
  | 8 => .forRange
  | 9 => .whileLoop
  | 10 => .callOrgan
  | _ => .whileLoop

structure LiveNode where
  op : Nat
  subop : Nat
  car : Nat
  modM : Nat
  imm : Int
  c0 : Int
  c1 : Int
  c2 : Int
  c3 : Int
  deriving Repr, DecidableEq

structure LiveProg where
  defaultMod : Nat
  root : Int
  nodes : List LiveNode
  deriving Repr, DecidableEq

structure LiveVal where
  car : Nat
  modM : Nat
  l0 : Int
  l1 : Int
  l2 : Int
  l3 : Int
  d0 : Int
  d1 : Int
  ar : Nat
  deriving Repr, DecidableEq

def liveI128Min : Int := -(2 ^ 127)
def liveI128Max : Int := 2 ^ 127 - 1

def inI128Live (x : Int) : Bool :=
  decide (liveI128Min ≤ x ∧ x ≤ liveI128Max)

def normMod (x : Int) (m : Nat) : Int :=
  if m = 0 then 0 else x % (m : Int)

def gcdNatFuel : Nat → Nat → Nat → Nat
  | 0, a, _ => a
  | fuel + 1, a, b => if b = 0 then a else gcdNatFuel fuel b (a % b)

def gcdNat (a b : Nat) : Nat :=
  gcdNatFuel (b + 1) a b

def mkI (x : Int) : LiveVal :=
  { car := 0, modM := 0, l0 := x, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }

def mkM (x : Int) (m : Nat) : LiveVal :=
  { car := 1, modM := m, l0 := normMod x m, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }

def mkQ (n d : Int) : LiveVal :=
  if d = 0 then { car := 2, modM := 0, l0 := 0, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
  else
    let s := if d < 0 then -1 else 1
    let sn := s * n
    let sd := s * d
    let g := Int.ofNat (gcdNat sn.natAbs sd.natAbs)
    let g' := if g = 0 then 1 else g
    { car := 2, modM := 0, l0 := sn / g', l1 := 0, l2 := 0, l3 := 0, d0 := sd / g', d1 := 1, ar := 1 }

def updSlot (slots : Nat → LiveVal) (idx : Nat) (v : LiveVal) : Nat → LiveVal :=
  fun k => if k = idx then v else slots k

def getNode? (nodes : List LiveNode) (nid : Int) : Option LiveNode :=
  if nid < 0 then none else nodes[nid.toNat]?

def evalAluLive (op car effMod : Nat) (a b : LiveVal) : Option LiveVal :=
  if car = 0 then
    match op with
    | 0 => let r := a.l0 + b.l0; if inI128Live r then some (mkI r) else none
    | 1 => let r := a.l0 - b.l0; if inI128Live r then some (mkI r) else none
    | 2 => let r := a.l0 * b.l0; if inI128Live r then some (mkI r) else none
    | 3 => if b.l0 = 0 then none else some (mkI (a.l0 / b.l0))
    | 8 => some (mkI (if a.l0 < b.l0 then 1 else 0))
    | 9 => some (mkI (if a.l0 ≤ b.l0 then 1 else 0))
    | 10 => some (mkI (if a.l0 = b.l0 then 1 else 0))
    | 11 => some (mkI (if a.l0 ≠ b.l0 then 1 else 0))
    | _ => none
  else if car = 1 then
    if effMod = 0 then none
    else
      let na := normMod a.l0 effMod
      let nb := normMod b.l0 effMod
      match op with
      | 0 => some (mkM (na + nb) effMod)
      | 1 => some (mkM (na - nb) effMod)
      | 2 => some (mkM (na * nb) effMod)
      | 8 => some (mkI (if na < nb then 1 else 0))
      | 9 => some (mkI (if na ≤ nb then 1 else 0))
      | 10 => some (mkI (if na = nb then 1 else 0))
      | 11 => some (mkI (if na ≠ nb then 1 else 0))
      | _ => none
  else if car = 2 then
    let an := a.l0
    let ad := if a.d0 = 0 then 1 else a.d0
    let bn := b.l0
    let bd := if b.d0 = 0 then 1 else b.d0
    match op with
    | 0 => some (mkQ (an * bd + bn * ad) (ad * bd))
    | 1 => some (mkQ (an * bd - bn * ad) (ad * bd))
    | 2 => some (mkQ (an * bn) (ad * bd))
    | 3 => if bn = 0 then none else some (mkQ (an * bd) (ad * bn))
    | 8 => some (mkI (if an * bd < bn * ad then 1 else 0))
    | 9 => some (mkI (if an * bd ≤ bn * ad then 1 else 0))
    | 10 => some (mkI (if an * bd = bn * ad then 1 else 0))
    | 11 => some (mkI (if an * bd ≠ bn * ad then 1 else 0))
    | _ => none
  else none

def runForRangeLive (step : (Nat → LiveVal) → Option LiveVal) (subop : Nat)
    (slots : Nat → LiveVal) (cur : Int) (rem : Nat) (acc : LiveVal) : Option LiveVal :=
  match rem with
  | 0 => some acc
  | r + 1 =>
    let sl1 := updSlot (updSlot slots subop (mkI cur)) (subop + 1) acc
    match step sl1 with
    | some acc' => runForRangeLive step subop slots (cur + 1) r acc'
    | none => none

def evalNodeLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) :
    Nat → Option LiveVal
  | 0 => none
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => none
    | some nd =>
      let effMod := if nd.modM = 0 then prog.defaultMod else nd.modM
      match opKind nd.op with
      | .lit =>
        if nd.car = 1 then some (mkM nd.imm effMod)
        else if nd.car = 2 then some (mkQ nd.imm 1)
        else some (mkI nd.imm)
      | .var => some (slots nd.subop)
      | .alu2 =>
        match evalNodeLive organs prog nd.c0 slots fuel, evalNodeLive organs prog nd.c1 slots fuel with
        | some va, some vb => evalAluLive nd.subop nd.car effMod va vb
        | _, _ => none
      | .tuple =>
        let g := fun cid => if cid < 0 then some (mkI 0) else evalNodeLive organs prog cid slots fuel
        match g nd.c0, g nd.c1, g nd.c2, g nd.c3 with
        | some v0, some v1, some v2, some v3 =>
          some { car := nd.car, modM := effMod, l0 := v0.l0, l1 := v1.l0, l2 := v2.l0, l3 := v3.l0, d0 := v0.d0, d1 := v1.d0, ar := nd.subop }
        | _, _, _, _ => none
      | .proj =>
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some tv =>
          if nd.subop ≥ tv.ar then none
          else
            let lx := if nd.subop = 0 then tv.l0 else if nd.subop = 1 then tv.l1 else if nd.subop = 2 then tv.l2 else tv.l3
            let dx := if nd.subop = 0 then tv.d0 else if nd.subop = 1 then tv.d1 else 1
            if tv.car = 2 then some (mkQ lx dx)
            else if tv.car = 1 then some (mkM lx tv.modM)
            else some (mkI lx)
        | none => none
      | .letBind =>
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some bv => evalNodeLive organs prog nd.c1 (updSlot slots nd.subop bv) fuel
        | none => none
      | .select =>
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some cv => if cv.l0 ≠ 0 then evalNodeLive organs prog nd.c1 slots fuel else evalNodeLive organs prog nd.c2 slots fuel
        | none => none
      | .forRange =>
        match evalNodeLive organs prog nd.c0 slots fuel,
              evalNodeLive organs prog nd.c1 slots fuel,
              evalNodeLive organs prog nd.c2 slots fuel with
        | some loV, some hiV, some initAcc =>
          if hiV.l0 < loV.l0 then some initAcc
          else
            let span := (hiV.l0 - loV.l0).toNat + 1
            runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
        | _, _, _ => none
      | .callOrgan =>
        let oid := nd.imm.toNat
        match organs.find? (fun p => p.1 = oid) with
        | none => none
        | some (_, cp) =>
          let argSlot := fun k =>
            let cid := if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1
            if cid < 0 then mkI 0 else match evalNodeLive organs prog cid slots fuel with | some v => v | none => mkI 0
          evalNodeLive organs cp cp.root argSlot fuel
      | .arrLoad | .whileLoop => none

def runForRangeTimed (step : (Nat → LiveVal) → Option (LiveVal × Nat)) (subop : Nat)
    (slots : Nat → LiveVal) (cur : Int) (rem : Nat) (acc : LiveVal) : Option (LiveVal × Nat) :=
  match rem with
  | 0 => some (acc, 0)
  | r + 1 =>
    let sl1 := updSlot (updSlot slots subop (mkI cur)) (subop + 1) acc
    match step sl1 with
    | some (acc', tstep) =>
      match runForRangeTimed step subop slots (cur + 1) r acc' with
      | some (fin, trest) => some (fin, tstep + trest)
      | none => none
    | none => none

def evalNodeTimed (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) :
    Nat → Option (LiveVal × Nat)
  | 0 => none
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => none
    | some nd =>
      let effMod := if nd.modM = 0 then prog.defaultMod else nd.modM
      match opKind nd.op with
      | .lit =>
        if nd.car = 1 then some (mkM nd.imm effMod, 1)
        else if nd.car = 2 then some (mkQ nd.imm 1, 1)
        else some (mkI nd.imm, 1)
      | .var => some (slots nd.subop, 1)
      | .alu2 =>
        match evalNodeTimed organs prog nd.c0 slots fuel, evalNodeTimed organs prog nd.c1 slots fuel with
        | some (va, t0), some (vb, t1) =>
          match evalAluLive nd.subop nd.car effMod va vb with
          | some r => some (r, 1 + t0 + t1)
          | none => none
        | _, _ => none
      | .tuple =>
        let g := fun cid => if cid < 0 then some (mkI 0, 0) else evalNodeTimed organs prog cid slots fuel
        match g nd.c0, g nd.c1, g nd.c2, g nd.c3 with
        | some (v0, t0), some (v1, t1), some (v2, t2), some (v3, t3) =>
          some ({ car := nd.car, modM := effMod, l0 := v0.l0, l1 := v1.l0, l2 := v2.l0, l3 := v3.l0, d0 := v0.d0, d1 := v1.d0, ar := nd.subop },
                1 + t0 + t1 + t2 + t3)
        | _, _, _, _ => none
      | .proj =>
        match evalNodeTimed organs prog nd.c0 slots fuel with
        | some (tv, t0) =>
          if nd.subop ≥ tv.ar then none
          else
            let lx := if nd.subop = 0 then tv.l0 else if nd.subop = 1 then tv.l1 else if nd.subop = 2 then tv.l2 else tv.l3
            let dx := if nd.subop = 0 then tv.d0 else if nd.subop = 1 then tv.d1 else 1
            if tv.car = 2 then some (mkQ lx dx, 1 + t0)
            else if tv.car = 1 then some (mkM lx tv.modM, 1 + t0)
            else some (mkI lx, 1 + t0)
        | none => none
      | .letBind =>
        match evalNodeTimed organs prog nd.c0 slots fuel with
        | some (bv, t0) =>
          match evalNodeTimed organs prog nd.c1 (updSlot slots nd.subop bv) fuel with
          | some (rv, t1) => some (rv, 1 + t0 + t1)
          | none => none
        | none => none
      | .select =>
        match evalNodeTimed organs prog nd.c0 slots fuel with
        | some (cv, tc) =>
          if cv.l0 ≠ 0 then
            match evalNodeTimed organs prog nd.c1 slots fuel with
            | some (rv, tb) => some (rv, 1 + tc + tb)
            | none => none
          else
            match evalNodeTimed organs prog nd.c2 slots fuel with
            | some (rv, tb) => some (rv, 1 + tc + tb)
            | none => none
        | none => none
      | .forRange =>
        match evalNodeTimed organs prog nd.c0 slots fuel,
              evalNodeTimed organs prog nd.c1 slots fuel,
              evalNodeTimed organs prog nd.c2 slots fuel with
        | some (loV, tlo), some (hiV, thi), some (initAcc, tinit) =>
          if hiV.l0 < loV.l0 then some (initAcc, 1 + tlo + thi + tinit)
          else
            let span := (hiV.l0 - loV.l0).toNat + 1
            match runForRangeTimed (fun sl1 => evalNodeTimed organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc with
            | some (res, tloop) => some (res, 1 + tlo + thi + tinit + tloop)
            | none => none
        | _, _, _ => none
      | .callOrgan =>
        let oid := nd.imm.toNat
        match organs.find? (fun p => p.1 = oid) with
        | none => none
        | some (_, cp) =>
          let cg := fun cid => if cid < 0 then (mkI 0, 0) else match evalNodeTimed organs prog cid slots fuel with | some p => p | none => (mkI 0, 0)
          let argSlot := fun k =>
            let cid := if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1
            (cg cid).1
          let argTicks := (cg nd.c0).2 + (cg nd.c1).2 + (cg nd.c2).2 + (cg nd.c3).2
          match evalNodeTimed organs cp cp.root argSlot fuel with
          | some (rv, tr) => some (rv, 1 + argTicks + tr)
          | none => none
      | .arrLoad | .whileLoop => none

def noForRangeNode (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) : Nat → Bool
  | 0 => false
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => true
    | some nd =>
      match opKind nd.op with
      | .lit | .var => true
      | .alu2 => noForRangeNode organs prog nd.c0 fuel && noForRangeNode organs prog nd.c1 fuel
      | .tuple =>
        let g := fun cid => if cid < 0 then true else noForRangeNode organs prog cid fuel
        g nd.c0 && g nd.c1 && g nd.c2 && g nd.c3
      | .proj => noForRangeNode organs prog nd.c0 fuel
      | .letBind => noForRangeNode organs prog nd.c0 fuel && noForRangeNode organs prog nd.c1 fuel
      | .select => noForRangeNode organs prog nd.c0 fuel && noForRangeNode organs prog nd.c1 fuel && noForRangeNode organs prog nd.c2 fuel
      | .callOrgan =>
        let g := fun cid => if cid < 0 then true else noForRangeNode organs prog cid fuel
        let argsOk := g nd.c0 && g nd.c1 && g nd.c2 && g nd.c3
        match organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => argsOk
        | some (_, cp) => argsOk && noForRangeNode organs cp cp.root fuel
      | .forRange | .arrLoad | .whileLoop => false

def staticMaxTicksNode (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) : Nat → Nat
  | 0 => 0
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => 0
    | some nd =>
      match opKind nd.op with
      | .lit | .var => 1
      | .alu2 => 1 + staticMaxTicksNode organs prog nd.c0 fuel + staticMaxTicksNode organs prog nd.c1 fuel
      | .tuple =>
        let g := fun cid => if cid < 0 then 0 else staticMaxTicksNode organs prog cid fuel
        1 + g nd.c0 + g nd.c1 + g nd.c2 + g nd.c3
      | .proj => 1 + staticMaxTicksNode organs prog nd.c0 fuel
      | .letBind => 1 + staticMaxTicksNode organs prog nd.c0 fuel + staticMaxTicksNode organs prog nd.c1 fuel
      | .select =>
        1 + staticMaxTicksNode organs prog nd.c0 fuel +
          Nat.max (staticMaxTicksNode organs prog nd.c1 fuel) (staticMaxTicksNode organs prog nd.c2 fuel)
      | .callOrgan =>
        let g := fun cid => if cid < 0 then 0 else staticMaxTicksNode organs prog cid fuel
        let a := g nd.c0 + g nd.c1 + g nd.c2 + g nd.c3
        match organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => 1 + a
        | some (_, cp) => 1 + a + staticMaxTicksNode organs cp cp.root fuel
      | .forRange | .arrLoad | .whileLoop => 0

theorem evalNodeTimed_fst_of_noForRange
    (organs : List (Nat × LiveProg)) (fuel : Nat) :
    ∀ (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal),
      noForRangeNode organs prog nid fuel = true →
      (evalNodeTimed organs prog nid slots fuel).map Prod.fst =
        evalNodeLive organs prog nid slots fuel := by
  induction fuel with
  | zero =>
    intro prog nid slots hnf
    simp [noForRangeNode] at hnf
  | succ f ih =>
    intro prog nid slots hnf
    simp only [evalNodeTimed, evalNodeLive]
    cases hnd : getNode? prog.nodes nid with
    | none => rfl
    | some nd =>
      simp only [noForRangeNode, hnd] at hnf
      dsimp only
      cases hop : opKind nd.op with
      | lit =>
        by_cases hc1 : nd.car = 1
        · simp [hc1]
        · by_cases hc2 : nd.car = 2 <;> simp [hc1, hc2]
      | var => rfl
      | alu2 =>
        simp only [hop, Bool.and_eq_true] at hnf
        have e0 := ih prog nd.c0 slots hnf.1
        have e1 := ih prog nd.c1 slots hnf.2
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f <;>
        cases ht1 : evalNodeTimed organs prog nd.c1 slots f <;>
        simp only [ht0, ht1, Option.map] at e0 e1 <;>
        simp only [← e0, ← e1] <;> try rfl
        rename_i p0 p1
        cases evalAluLive nd.subop nd.car (if nd.modM = 0 then prog.defaultMod else nd.modM) p0.1 p1.1 <;> rfl
      | tuple =>
        simp only [hop, Bool.and_eq_true] at hnf
        have hsub : ∀ cid, (if cid < 0 then true else noForRangeNode organs prog cid f) = true →
            (if cid < 0 then some (mkI 0, 0) else evalNodeTimed organs prog cid slots f).map Prod.fst =
              (if cid < 0 then some (mkI 0) else evalNodeLive organs prog cid slots f) := by
          intro cid hc
          by_cases hneg : cid < 0
          · simp [hneg]
          · simp only [hneg, ↓reduceIte] at hc ⊢; exact ih prog cid slots hc
        have e0 := hsub nd.c0 hnf.1.1.1
        have e1 := hsub nd.c1 hnf.1.1.2
        have e2 := hsub nd.c2 hnf.1.2
        have e3 := hsub nd.c3 hnf.2
        generalize (if nd.c0 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c0 slots f) = g0 at e0 ⊢
        generalize (if nd.c1 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c1 slots f) = g1 at e1 ⊢
        generalize (if nd.c2 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c2 slots f) = g2 at e2 ⊢
        generalize (if nd.c3 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c3 slots f) = g3 at e3 ⊢
        rw [← e0, ← e1, ← e2, ← e3]
        cases g0 <;> cases g1 <;> cases g2 <;> cases g3 <;> rfl
      | proj =>
        simp only [hop] at hnf
        have e0 := ih prog nd.c0 slots hnf
        rw [← e0]
        cases evalNodeTimed organs prog nd.c0 slots f with
        | none => rfl
        | some p =>
          dsimp only [Option.map]
          by_cases hge : nd.subop ≥ p.1.ar
          · simp [hge]
          · by_cases hc2 : p.1.car = 2
            · simp [hge, hc2]
            · by_cases hc1 : p.1.car = 1 <;> simp [hge, hc2, hc1]
      | letBind =>
        simp only [hop, Bool.and_eq_true] at hnf
        have e0 := ih prog nd.c0 slots hnf.1
        rw [← e0]
        cases evalNodeTimed organs prog nd.c0 slots f with
        | none => rfl
        | some p0 =>
          dsimp only [Option.map]
          have e1 := ih prog nd.c1 (updSlot slots nd.subop p0.1) hnf.2
          rw [← e1]
          cases evalNodeTimed organs prog nd.c1 (updSlot slots nd.subop p0.1) f <;> rfl
      | select =>
        simp only [hop, Bool.and_eq_true] at hnf
        have e0 := ih prog nd.c0 slots hnf.1.1
        have e1 := ih prog nd.c1 slots hnf.1.2
        have e2 := ih prog nd.c2 slots hnf.2
        rw [← e0]
        cases evalNodeTimed organs prog nd.c0 slots f with
        | none => rfl
        | some pc =>
          by_cases hnz : pc.1.l0 ≠ 0
          · cases ht1 : evalNodeTimed organs prog nd.c1 slots f with
            | none => simp [hnz, ht1] at e1 ⊢; exact e1
            | some p1 => simp [hnz, ht1] at e1 ⊢; exact e1
          · cases ht2 : evalNodeTimed organs prog nd.c2 slots f with
            | none => simp [hnz, ht2] at e2 ⊢; exact e2
            | some p2 => simp [hnz, ht2] at e2 ⊢; exact e2
      | callOrgan =>
        simp only [hop] at hnf
        cases hfind : organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => rfl
        | some cp =>
          simp only [hfind, Bool.and_eq_true] at hnf
          dsimp only
          have harg : (fun k =>
              (if (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1) < 0 then
                  (mkI 0, 0)
                else
                  match evalNodeTimed organs prog
                    (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1)
                    slots f with | some p => p | none => (mkI 0, 0)).1) =
            (fun k =>
              if (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1) < 0 then
                mkI 0
              else
                match evalNodeLive organs prog
                  (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1)
                  slots f with | some v => v | none => mkI 0) := by
            funext k
            by_cases hk0 : k = 0
            · subst hk0; simp only [↓reduceIte]
              by_cases hc : nd.c0 < 0
              · simp [hc]
              · have := ih prog nd.c0 slots (by simpa [hc] using hnf.1.1.1.1)
                rw [← this]; simp only [hc, ↓reduceIte]
                cases evalNodeTimed organs prog nd.c0 slots f <;> rfl
            · by_cases hk1 : k = 1
              · subst hk1; simp only [hk0, ↓reduceIte]
                by_cases hc : nd.c1 < 0
                · simp [hc]
                · have := ih prog nd.c1 slots (by simpa [hc] using hnf.1.1.1.2)
                  rw [← this]; simp only [hc, ↓reduceIte]
                  cases evalNodeTimed organs prog nd.c1 slots f <;> rfl
              · by_cases hk2 : k = 2
                · subst hk2; simp only [hk0, hk1, ↓reduceIte]
                  by_cases hc : nd.c2 < 0
                  · simp [hc]
                  · have := ih prog nd.c2 slots (by simpa [hc] using hnf.1.1.2)
                    rw [← this]; simp only [hc, ↓reduceIte]
                    cases evalNodeTimed organs prog nd.c2 slots f <;> rfl
                · by_cases hk3 : k = 3
                  · subst hk3; simp only [hk0, hk1, hk2, ↓reduceIte]
                    by_cases hc : nd.c3 < 0
                    · simp [hc]
                    · have := ih prog nd.c3 slots (by simpa [hc] using hnf.1.2)
                      rw [← this]; simp only [hc, ↓reduceIte]
                      cases evalNodeTimed organs prog nd.c3 slots f <;> rfl
                  · simp [hk0, hk1, hk2, hk3]
          rw [harg]
          let argf : Nat → LiveVal := (fun k =>
            if (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1) < 0 then
              mkI 0
            else
              match evalNodeLive organs prog
                (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1)
                slots f with | some v => v | none => mkI 0)
          have hsub := ih cp.2 cp.2.root argf hnf.2
          rw [← hsub]
          cases evalNodeTimed organs cp.2 cp.2.root argf f <;> rfl
      | forRange | arrLoad | whileLoop =>
        simp [hop] at hnf

theorem evalNodeTimed_snd_le_static
    (organs : List (Nat × LiveProg)) (fuel : Nat) :
    ∀ (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) (v : LiveVal) (t : Nat),
      noForRangeNode organs prog nid fuel = true →
      evalNodeTimed organs prog nid slots fuel = some (v, t) →
      t ≤ staticMaxTicksNode organs prog nid fuel := by
  induction fuel with
  | zero =>
    intro prog nid slots v t _ hev
    simp [evalNodeTimed] at hev
  | succ f ih =>
    intro prog nid slots v t hnf hev
    simp only [evalNodeTimed] at hev
    simp only [staticMaxTicksNode]
    cases hnd : getNode? prog.nodes nid with
    | none => simp [hnd] at hev
    | some nd =>
      simp only [noForRangeNode, hnd] at hnf
      simp only [hnd] at hev
      dsimp only at hev hnf ⊢
      cases hop : opKind nd.op with
      | lit =>
        simp only [hop] at hev ⊢
        by_cases hc1 : nd.car = 1
        · simp [hc1] at hev; exact Nat.le_of_eq hev.2.symm
        · by_cases hc2 : nd.car = 2 <;> simp [hc1, hc2] at hev <;> exact Nat.le_of_eq hev.2.symm
      | var =>
        simp only [hop, Option.some.injEq, Prod.mk.injEq] at hev
        exact Nat.le_of_eq hev.2.symm
      | alu2 =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f with
        | none => simp [ht0] at hev
        | some p0 =>
          cases ht1 : evalNodeTimed organs prog nd.c1 slots f with
          | none => simp [ht0, ht1] at hev
          | some p1 =>
            simp only [ht0, ht1] at hev
            cases ha : evalAluLive nd.subop nd.car (if nd.modM = 0 then prog.defaultMod else nd.modM) p0.1 p1.1 with
            | none => simp [ha] at hev
            | some r =>
              simp only [ha, Option.some.injEq, Prod.mk.injEq] at hev
              have b0 := ih prog nd.c0 slots p0.1 p0.2 hnf.1 ht0
              have b1 := ih prog nd.c1 slots p1.1 p1.2 hnf.2 ht1
              omega
      | tuple =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        have hb : ∀ cid p, (if cid < 0 then true else noForRangeNode organs prog cid f) = true →
            (if cid < 0 then some (mkI 0, 0) else evalNodeTimed organs prog cid slots f) = some p →
            p.2 ≤ (if cid < 0 then 0 else staticMaxTicksNode organs prog cid f) := by
          intro cid p hc hx
          by_cases hneg : cid < 0
          · simp only [hneg, ↓reduceIte, Option.some.injEq] at hx; subst hx; simp [hneg]
          · simp only [hneg, ↓reduceIte] at hc hx ⊢; exact ih prog cid slots p.1 p.2 hc hx
        cases hg0 : (if nd.c0 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c0 slots f) with
        | none => simp [hg0] at hev
        | some p0 =>
          cases hg1 : (if nd.c1 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c1 slots f) with
          | none => simp [hg0, hg1] at hev
          | some p1 =>
            cases hg2 : (if nd.c2 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c2 slots f) with
            | none => simp [hg0, hg1, hg2] at hev
            | some p2 =>
              cases hg3 : (if nd.c3 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c3 slots f) with
              | none => simp [hg0, hg1, hg2, hg3] at hev
              | some p3 =>
                simp only [hg0, hg1, hg2, hg3, Option.some.injEq, Prod.mk.injEq] at hev
                have b0 := hb nd.c0 p0 hnf.1.1.1 hg0
                have b1 := hb nd.c1 p1 hnf.1.1.2 hg1
                have b2 := hb nd.c2 p2 hnf.1.2 hg2
                have b3 := hb nd.c3 p3 hnf.2 hg3
                omega
      | proj =>
        simp only [hop] at hnf hev ⊢
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f with
        | none => simp [ht0] at hev
        | some p0 =>
          simp only [ht0] at hev
          by_cases hge : nd.subop ≥ p0.1.ar
          · simp [hge] at hev
          · have b0 := ih prog nd.c0 slots p0.1 p0.2 hnf ht0
            by_cases hc2 : p0.1.car = 2
            · simp [hge, hc2] at hev; omega
            · by_cases hc1 : p0.1.car = 1 <;> simp [hge, hc2, hc1] at hev <;> omega
      | letBind =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f with
        | none => simp [ht0] at hev
        | some p0 =>
          simp only [ht0] at hev
          cases ht1 : evalNodeTimed organs prog nd.c1 (updSlot slots nd.subop p0.1) f with
          | none => simp [ht1] at hev
          | some p1 =>
            simp only [ht1, Option.some.injEq, Prod.mk.injEq] at hev
            have b0 := ih prog nd.c0 slots p0.1 p0.2 hnf.1 ht0
            have b1 := ih prog nd.c1 (updSlot slots nd.subop p0.1) p1.1 p1.2 hnf.2 ht1
            omega
      | select =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        cases htc : evalNodeTimed organs prog nd.c0 slots f with
        | none => rw [htc] at hev; cases hev
        | some pc =>
          rw [htc] at hev
          dsimp only at hev
          have bc := ih prog nd.c0 slots pc.1 pc.2 hnf.1.1 htc
          split at hev
          · cases htb : evalNodeTimed organs prog nd.c1 slots f with
            | none => rw [htb] at hev; cases hev
            | some pb =>
              simp only [htb, Option.some.injEq, Prod.mk.injEq] at hev
              have bb := ih prog nd.c1 slots pb.1 pb.2 hnf.1.2 htb
              have hm := Nat.le_max_left (staticMaxTicksNode organs prog nd.c1 f) (staticMaxTicksNode organs prog nd.c2 f)
              simp only [Nat.max_def] at hm ⊢
              omega
          · cases htb : evalNodeTimed organs prog nd.c2 slots f with
            | none => rw [htb] at hev; cases hev
            | some pb =>
              simp only [htb, Option.some.injEq, Prod.mk.injEq] at hev
              have bb := ih prog nd.c2 slots pb.1 pb.2 hnf.2 htb
              have hm := Nat.le_max_right (staticMaxTicksNode organs prog nd.c1 f) (staticMaxTicksNode organs prog nd.c2 f)
              simp only [Nat.max_def] at hm ⊢
              omega
      | callOrgan =>
        simp only [hop] at hnf hev
        dsimp only
        cases hfind : organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => rw [hfind] at hev; cases hev
        | some cp =>
          simp only [hfind, Bool.and_eq_true] at hnf hev ⊢
          have hb : ∀ cid, (if cid < 0 then true else noForRangeNode organs prog cid f) = true →
              (if cid < 0 then (mkI 0, 0) else match evalNodeTimed organs prog cid slots f with | some p => p | none => (mkI 0, 0)).2 ≤
                (if cid < 0 then 0 else staticMaxTicksNode organs prog cid f) := by
            intro cid hc
            by_cases hneg : cid < 0
            · simp [hneg]
            · simp only [hneg, ↓reduceIte] at hc ⊢
              cases hec : evalNodeTimed organs prog cid slots f with
              | none => exact Nat.zero_le _
              | some p => exact ih prog cid slots p.1 p.2 hc hec
          have ba0 := hb nd.c0 hnf.1.1.1.1
          have ba1 := hb nd.c1 hnf.1.1.1.2
          have ba2 := hb nd.c2 hnf.1.1.2
          have ba3 := hb nd.c3 hnf.1.2
          split at hev
          · rename_i rv tr hcr
            simp only [Option.some.injEq, Prod.mk.injEq] at hev
            have bcr := ih cp.2 cp.2.root _ rv tr hnf.2 hcr
            omega
          · contradiction
      | forRange | arrLoad | whileLoop =>
        simp [hop] at hnf

def runLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (args : List LiveVal) (fuel : Nat) : Option LiveVal :=
  let sl := fun k => match args[k]? with | some v => v | none => mkI 0
  evalNodeLive organs prog prog.root sl fuel

def runLiveWithBudget (organs : List (Nat × LiveProg)) (prog : LiveProg) (args : List LiveVal) (fuel budget : Nat) : Option LiveVal :=
  let sl := fun k => match args[k]? with | some v => v | none => mkI 0
  match evalNodeTimed organs prog prog.root sl fuel with
  | some (v, used) => if used ≤ budget then some v else none
  | none => none

theorem runLive_loopFree_implies_runLiveWithBudget
    {organs : List (Nat × LiveProg)} {prog : LiveProg} {args : List LiveVal} {fuel budget : Nat} {v : LiveVal}
    (h_val : runLive organs prog args fuel = some v)
    (h_nf : noForRangeNode organs prog prog.root fuel = true)
    (h_bd : staticMaxTicksNode organs prog prog.root fuel ≤ budget) :
    runLiveWithBudget organs prog args fuel budget = some v := by
  unfold runLiveWithBudget
  unfold runLive at h_val
  have hfst := evalNodeTimed_fst_of_noForRange organs fuel prog prog.root
    (fun k => match args[k]? with | some a => a | none => mkI 0) h_nf
  rw [h_val] at hfst
  dsimp only
  cases ht : evalNodeTimed organs prog prog.root
      (fun k => match args[k]? with | some a => a | none => mkI 0) fuel with
  | none => simp [ht] at hfst
  | some p =>
    simp only [ht, Option.map, Option.some.injEq] at hfst
    have hle := evalNodeTimed_snd_le_static organs fuel prog prog.root
      (fun k => match args[k]? with | some a => a | none => mkI 0) p.1 p.2 h_nf ht
    have hok : p.2 ≤ budget := Nat.le_trans hle h_bd
    simp [hok, hfst]

theorem evalNode_const_i128 {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 0) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkI v) := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc, hi]

theorem evalNode_const_modM {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) (eff : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 1)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkM v eff) := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc, heff, hi]

theorem evalNode_param_at {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (k : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 1) (hs : nd.subop = k) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (slots k) := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hs]

theorem evalNode_alu2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (subop car eff : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {va vb : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 3)
    (hs : nd.subop = subop) (hcar : nd.car = car)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some va)
    (h1 : evalNodeLive organs prog c1 slots fuel = some vb) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalAluLive subop car eff va vb := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hs, hcar, heff, hc0, hc1, h0, h1]

theorem evalNode_tuple2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (car eff subop : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {v0 v1 : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 4)
    (hcar : nd.car = car) (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hs : nd.subop = subop) (hc0_eq : nd.c0 = c0) (hc1_eq : nd.c1 = c1)
    (hc2 : nd.c2 < 0) (hc3 : nd.c3 < 0) (hc0 : 0 ≤ c0) (hc1 : 0 ≤ c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some v0)
    (h1 : evalNodeLive organs prog c1 slots fuel = some v1) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      some { car := car, modM := eff, l0 := v0.l0, l1 := v1.l0, l2 := 0, l3 := 0, d0 := v0.d0, d1 := v1.d0, ar := subop } := by
  rw [evalNodeLive, hg]
  have hn0 : ¬ (c0 < 0) := by omega
  have hn1 : ¬ (c1 < 0) := by omega
  simp [opKind, ho, hcar, heff, hs, hc0_eq, hc1_eq, hn0, hn1, hc2, hc3, h0, h1, mkI]

theorem evalNode_proj_i128_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (idx : Nat) (c0 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {tv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 5)
    (hs : nd.subop = idx) (hc0 : nd.c0 = c0)
    (h0 : evalNodeLive organs prog c0 slots fuel = some tv)
    (hcar : tv.car = 0) (har : idx < tv.ar) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      some (mkI (if idx = 0 then tv.l0 else if idx = 1 then tv.l1 else if idx = 2 then tv.l2 else tv.l3)) := by
  rw [evalNodeLive, hg]
  have hge : ¬ (idx ≥ tv.ar) := by omega
  simp [opKind, ho, hs, hc0, h0, hcar, hge]

theorem evalNode_select_true_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (ht : cv.l0 ≠ 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c1 slots fuel := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc0, hc1, h0, ht]

theorem evalNode_select_false_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c2 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc2 : nd.c2 = c2)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (hf : cv.l0 = 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c2 slots fuel := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc0, hc2, h0, hf]

theorem evalNode_forRange {organs : List (Nat × LiveProg)} {prog : LiveProg} {nid : Int}
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 8) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      match evalNodeLive organs prog nd.c0 slots fuel,
            evalNodeLive organs prog nd.c1 slots fuel,
            evalNodeLive organs prog nd.c2 slots fuel with
      | some loV, some hiV, some initAcc =>
        if hiV.l0 < loV.l0 then some initAcc
        else
          let span := (hiV.l0 - loV.l0).toNat + 1
          runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
      | _, _, _ => none := by
  rw [evalNodeLive, hg]; simp [opKind, ho]

theorem evalNode_call2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid oid : Int) (c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cp : LiveProg}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 10)
    (himm : nd.imm = oid) (hc0_eq : nd.c0 = c0) (hc1_eq : nd.c1 = c1)
    (hf : organs.find? (fun p => p.1 = oid.toNat) = some (oid.toNat, cp))
    (hc0 : 0 ≤ c0) (hc1 : 0 ≤ c1) (hc2 : nd.c2 < 0) (hc3 : nd.c3 < 0)
    {v0 v1 : LiveVal}
    (h0 : evalNodeLive organs prog c0 slots fuel = some v0)
    (h1 : evalNodeLive organs prog c1 slots fuel = some v1) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      evalNodeLive organs cp cp.root (fun k => if k = 0 then v0 else if k = 1 then v1 else mkI 0) fuel := by
  rw [evalNodeLive, hg]
  have hn0 : ¬ (c0 < 0) := by omega
  have hn1 : ¬ (c1 < 0) := by omega
  simp [opKind, ho, himm, hc0_eq, hc1_eq, hf]
  congr 1
  funext k
  rcases k with _ | _ | _ | _ | k
  · simp [hn0, h0]
  · simp [hn1, h1]
  · simp [hc2]
  · simp [hc3]
  · simp

theorem evalNodeTimed_const_i128 {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 0) (hi : nd.imm = v) :
    evalNodeTimed organs prog nid slots (fuel + 1) = some (mkI v, 1) := by
  rw [evalNodeTimed, hg]; simp [opKind, ho, hc, hi]

theorem evalNodeTimed_param_at {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (k : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 1) (hs : nd.subop = k) :
    evalNodeTimed organs prog nid slots (fuel + 1) = some (slots k, 1) := by
  rw [evalNodeTimed, hg]; simp [opKind, ho, hs]

theorem evalNodeTimed_alu2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (subop car eff : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {va vb vr : LiveVal} {t0 t1 : Nat}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 3)
    (hs : nd.subop = subop) (hcar : nd.car = car)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeTimed organs prog c0 slots fuel = some (va, t0))
    (h1 : evalNodeTimed organs prog c1 slots fuel = some (vb, t1))
    (ha : evalAluLive subop car eff va vb = some vr) :
    evalNodeTimed organs prog nid slots (fuel + 1) = some (vr, 1 + t0 + t1) := by
  rw [evalNodeTimed, hg]; simp [opKind, ho, hs, hcar, heff, hc0, hc1, h0, h1, ha]

theorem evalNodeTimed_forRange {organs : List (Nat × LiveProg)} {prog : LiveProg} {nid : Int}
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 8) :
    evalNodeTimed organs prog nid slots (fuel + 1) =
      match evalNodeTimed organs prog nd.c0 slots fuel,
            evalNodeTimed organs prog nd.c1 slots fuel,
            evalNodeTimed organs prog nd.c2 slots fuel with
      | some (loV, tlo), some (hiV, thi), some (initAcc, tinit) =>
        if hiV.l0 < loV.l0 then some (initAcc, 1 + tlo + thi + tinit)
        else
          let span := (hiV.l0 - loV.l0).toNat + 1
          match runForRangeTimed (fun sl1 => evalNodeTimed organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc with
          | some (res, tloop) => some (res, 1 + tlo + thi + tinit + tloop)
          | none => none
      | _, _, _ => none := by
  rw [evalNodeTimed, hg]; simp [opKind, ho]

theorem runLive_1 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 : LiveVal) :
    runLive organs prog [v0] m =
      evalNodeLive organs prog r (fun j => match [v0][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem runLive_2 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 v1 : LiveVal) :
    runLive organs prog [v0, v1] m =
      evalNodeLive organs prog r (fun j => match [v0, v1][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem runLive_4 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 v1 v2 v3 : LiveVal) :
    runLive organs prog [v0, v1, v2, v3] m =
      evalNodeLive organs prog r (fun j => match [v0, v1, v2, v3][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem inI128Live_of_bounds {x : Int} (h : liveI128Min ≤ x ∧ x ≤ liveI128Max) :
    inI128Live x = true := by
  simp only [inI128Live, decide_eq_true_eq]; exact h

theorem inI128Live_of_small {x : Int} (h1 : -100000000000000000000 ≤ x) (h2 : x ≤ 100000000000000000000) :
    inI128Live x = true := by
  have hlo : liveI128Min ≤ -100000000000000000000 := by decide
  have hhi : (100000000000000000000 : Int) ≤ liveI128Max := by decide
  exact inI128Live_of_bounds ⟨Int.le_trans hlo h1, Int.le_trans h2 hhi⟩

theorem evalAlu_i128_add {m : Nat} {x y : Int} (h : inI128Live (x + y) = true) :
    evalAluLive 0 0 m (mkI x) (mkI y) = some (mkI (x + y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_sub {m : Nat} {x y : Int} (h : inI128Live (x - y) = true) :
    evalAluLive 1 0 m (mkI x) (mkI y) = some (mkI (x - y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_mul {m : Nat} {x y : Int} (h : inI128Live (x * y) = true) :
    evalAluLive 2 0 m (mkI x) (mkI y) = some (mkI (x * y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_div {m : Nat} {x y : Int} (hy : y ≠ 0) :
    evalAluLive 3 0 m (mkI x) (mkI y) = some (mkI (x / y)) := by simp [evalAluLive, mkI, hy]

theorem evalAlu_i128_lt {m : Nat} {x y : Int} :
    evalAluLive 8 0 m (mkI x) (mkI y) = some (mkI (if x < y then 1 else 0)) := rfl

theorem evalAlu_i128_le {m : Nat} {x y : Int} :
    evalAluLive 9 0 m (mkI x) (mkI y) = some (mkI (if x ≤ y then 1 else 0)) := rfl

theorem evalAlu_i128_eq {m : Nat} {x y : Int} :
    evalAluLive 10 0 m (mkI x) (mkI y) = some (mkI (if x = y then 1 else 0)) := rfl

theorem evalAlu_mod_add {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 0 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) + (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, normMod, hm, Int.add_emod]

theorem evalAlu_mod_sub {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 1 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) - (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, normMod, hm, Int.sub_emod]

theorem evalAlu_mod_mul {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 2 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) * (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, normMod, hm, Int.mul_emod]

def checkExactRatAffineStep (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  match runLive organs p [mkQ 1 1, mkQ 0 1] fuel, runLive organs p [mkQ 0 1, mkQ 0 1] fuel with
  | some r1, some r2 =>
    decide (r1.ar = 2 ∧ r1.l0 > 0) && [(1, 2, 3, 5), (2, 3, 1, 7), (4, 5, 2, 3)].all fun (an, ad, bn, bd) =>
      match runLive organs p [mkQ an ad, mkQ bn bd] fuel with
      | some ov =>
        let ex0 := mkQ (r1.l0 * an) (r1.d0 * ad)
        let ex1 := mkQ (r1.l0 * bn * r2.d1 + r2.l1 * bd * r1.d0) (r1.d0 * bd * r2.d1)
        decide (ov.ar = 2 ∧ ov.l0 = ex0.l0 ∧ ov.d0 = ex0.d0 ∧ ov.l1 = ex1.l0 ∧ ov.d1 = ex1.d0)
      | none => false
  | _, _ => false

end FNColdLiveVerify

namespace FNAuthorityTrusted
open FNColdLiveVerify

def _authority_ast_sha256 : String := "0b1c8ffd4ebdbd2730eef12617f0615a5ab934e690ee1098c5cd38609e76b584"
def _authority_task_spec_id : String := "EXP2_ROT345_STEP"
def _authority_spec_sha256 : String := "95cc6cadf2d4950e3c98cb055a46a87896e9efe4fb5b764387e5e19d43cd7566"

def org_0 : LiveProg :=
  { defaultMod := 0, root := 6, nodes := [
      { op := 0, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 3, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 3, c2 := -1, c3 := -1 },
      { op := 8, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 2, c2 := 0, c3 := 5 }
    ] }

def org_1 : LiveProg :=
  { defaultMod := 7, root := 2, nodes := [
      { op := 1, subop := 0, car := 1, modM := 7, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 1, modM := 7, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 1, modM := 7, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }
    ] }

def org_2 : LiveProg :=
  { defaultMod := 0, root := 5, nodes := [
      { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (2 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 0, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 3, c2 := -1, c3 := -1 },
      { op := 3, subop := 3, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 1, c2 := -1, c3 := -1 }
    ] }

def org_3 : LiveProg :=
  { defaultMod := 0, root := 10, nodes := [
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (4 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 0, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 3, c1 := 1, c2 := -1, c3 := -1 },
      { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 5, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 3, c1 := 0, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 7, c1 := 8, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 6, c1 := 9, c2 := -1, c3 := -1 }
    ] }

def liveOrganTable : List (Nat × LiveProg) := [
  (0, org_0),
  (1, org_1),
  (2, org_2),
  (3, org_3)
]
end FNAuthorityTrusted

-- === UNTRUSTED_PROOF_BODY_BEGIN ===
namespace FNUntrustedCertProof
open FNAuthorityTrusted
open FNColdLiveVerify

theorem _authority_sig_bind (x y : Int) (hx : (-1000000000 : Int) ≤ x ∧ x ≤ 1000000000)
    (hy : (-1000000000 : Int) ≤ y ∧ y ≤ 1000000000) :
    runLiveWithBudget liveOrganTable org_3 [mkI x, mkI y] 6 32 =
      some { car := 0, modM := 0, l0 := (FNRefereePhysSpecs.specRot345 x y).1, l1 := (FNRefereePhysSpecs.specRot345 x y).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
  have h_val : runLive liveOrganTable org_3 [mkI x, mkI y] 6 =
      some { car := 0, modM := 0, l0 := 3 * x - 4 * y, l1 := 4 * x + 3 * y, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI x, mkI y][j]? with | some v => v | none => mkI 0
    have _hinv := FNPhysConstitutional.rot345_preserves_radius_sq x y
    rw [runLive_2 (r := 10) (f := 0) (k := 6) rfl rfl]
    have h0a : evalNodeLive liveOrganTable org_3 0 sl 2 = some (mkI x) := by
      rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl]; rfl
    have h0b : evalNodeLive liveOrganTable org_3 0 sl 2 = some (mkI x) := h0a
    have h1a : evalNodeLive liveOrganTable org_3 1 sl 2 = some (mkI y) := by
      rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl]; rfl
    have h1b : evalNodeLive liveOrganTable org_3 1 sl 2 = some (mkI y) := h1a
    have h2a : evalNodeLive liveOrganTable org_3 2 sl 2 = some (mkI 3) :=
      evalNode_const_i128 2 3 (nd := { op := 0, subop := 0, car := 0, modM := 0, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl
    have h2b : evalNodeLive liveOrganTable org_3 2 sl 2 = some (mkI 3) := h2a
    have h3a : evalNodeLive liveOrganTable org_3 3 sl 2 = some (mkI 4) :=
      evalNode_const_i128 3 4 (nd := { op := 0, subop := 0, car := 0, modM := 0, imm := (4 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl
    have h3b : evalNodeLive liveOrganTable org_3 3 sl 2 = some (mkI 4) := h3a
    have h4 : evalNodeLive liveOrganTable org_3 4 sl 3 = some (mkI (3 * x)) := by
      rw [evalNode_alu2_clean 4 2 0 0 2 0 (nd := { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 0, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h2a h0a]
      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
    have h5 : evalNodeLive liveOrganTable org_3 5 sl 3 = some (mkI (4 * y)) := by
      rw [evalNode_alu2_clean 5 2 0 0 3 1 (nd := { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 3, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h3a h1a]
      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
    have h7 : evalNodeLive liveOrganTable org_3 7 sl 3 = some (mkI (4 * x)) := by
      rw [evalNode_alu2_clean 7 2 0 0 3 0 (nd := { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 3, c1 := 0, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h3b h0b]
      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
    have h8 : evalNodeLive liveOrganTable org_3 8 sl 3 = some (mkI (3 * y)) := by
      rw [evalNode_alu2_clean 8 2 0 0 2 1 (nd := { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h2b h1b]
      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
    have h6 : evalNodeLive liveOrganTable org_3 6 sl 4 = some (mkI (3 * x - 4 * y)) := by
      rw [evalNode_alu2_clean 6 1 0 0 4 5 (nd := { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 5, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h4 h5]
      exact evalAlu_i128_sub (inI128Live_of_small (by omega) (by omega))
    have h9 : evalNodeLive liveOrganTable org_3 9 sl 4 = some (mkI (4 * x + 3 * y)) := by
      rw [evalNode_alu2_clean 9 0 0 0 7 8 (nd := { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 7, c1 := 8, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h7 h8]
      exact evalAlu_i128_add (inI128Live_of_small (by omega) (by omega))
    exact evalNode_tuple2_clean 10 0 0 2 6 9 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 6, c1 := 9, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h6 h9
  have h_eq : ({ car := 0, modM := 0, l0 := 3 * x - 4 * y, l1 := 4 * x + 3 * y, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =
      { car := 0, modM := 0, l0 := (FNRefereePhysSpecs.specRot345 x y).1, l1 := (FNRefereePhysSpecs.specRot345 x y).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := rfl
  rw [h_eq] at h_val
  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)
end FNUntrustedCertProof
-- === UNTRUSTED_PROOF_BODY_END ===

namespace FNRefereePropositionCheck
open FNAuthorityTrusted
open FNColdLiveVerify

theorem _referee_verified_proposition (x y : Int) (hx : (-1000000000 : Int) ≤ x ∧ x ≤ 1000000000) (hy : (-1000000000 : Int) ≤ y ∧ y ≤ 1000000000) :
    FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted.org_3 [FNColdLiveVerify.mkI x, FNColdLiveVerify.mkI y] 6 32 = some { car := 0, modM := 0, l0 := (FNRefereePhysSpecs.specRot345 x y).1, l1 := (FNRefereePhysSpecs.specRot345 x y).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } :=
  _root_.FNUntrustedCertProof._authority_sig_bind x y hx hy

end FNRefereePropositionCheck
#print axioms FNRefereePropositionCheck._referee_verified_proposition
