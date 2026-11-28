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

#print axioms checkedAdd_not_unconditionally_associative
#print axioms val4_mulLimbs4_eq_mul
#print axioms mulLimbs4_limbs_bounded
#print axioms shr64_floor_ceil_sound
#print axioms mulOutward_sound
#print axioms evalIntervalAst_sound
#print axioms rot345_preserves_radius_sq
#print axioms discrete_invariant_intersection_sound
#print axioms fastPowSucc_eq_powSucc
#print axioms fastPow_diverges_without_assoc_bool
#print axioms fastPow_diverges_without_assoc_int_sub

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

#print axioms sumUpToNat_twice
#print axioms closedTriangularSum_safe_and_exact
#print axioms modAdd_comm_assoc_bounded

end FNPhysConstitutional
