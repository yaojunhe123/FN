/-
  FN-v2.3-Final HELD-OUT REFEREE ONLY — PHYSICALLY ISOLATED FROM LEARNER CONSTITUTION
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
  Learners are strictly forbidden from reading or importing this file;
  learners receive only black-box Pass/Fail verdicts and single counterexamples.
-/

namespace FNHeldOutReferee

def i128Max : Int := (2 ^ 127 : Int) - 1
def i128Min : Int := -(2 ^ 127 : Int)
def inI128 (x : Int) : Bool := decide (i128Min ≤ x ∧ x ≤ i128Max)

theorem quartic_convex_safe_domain_bound
    (x p1 p2 p3 : Int)
    (hx0 : 0 ≤ x) (hx1 : x ≤ 10000000)
    (hp10 : 1 ≤ p1) (hp11 : p1 ≤ 1000000)
    (hp20 : 0 ≤ p2) (hp21 : p2 ≤ 1000000)
    (hp30 : 0 ≤ p3) (hp31 : p3 ≤ 1000000000000000000) :
    inI128 (p1 * x * x * x * x + p2 * x * x - p3 * x) = true := by
  have hx2_nonneg : 0 ≤ x * x := Int.mul_nonneg hx0 hx0
  have hx2_ub : x * x ≤ 100000000000000 :=
    Int.mul_le_mul hx1 hx1 hx0 (by decide)
  have hx4_nonneg : 0 ≤ (x * x) * (x * x) := Int.mul_nonneg hx2_nonneg hx2_nonneg
  have hx4_ub : (x * x) * (x * x) ≤ 10000000000000000000000000000 :=
    Int.mul_le_mul hx2_ub hx2_ub hx2_nonneg (by decide)
  have hreassoc1 : p1 * x * x * x * x = p1 * ((x * x) * (x * x)) := by
    rw [Int.mul_assoc p1 x x, Int.mul_assoc p1 (x * x) x, Int.mul_assoc p1 ((x * x) * x) x,
        Int.mul_assoc (x * x) x x]
  have hreassoc2 : p2 * x * x = p2 * (x * x) := Int.mul_assoc p2 x x
  have ht1_nonneg : 0 ≤ p1 * ((x * x) * (x * x)) := Int.mul_nonneg (by omega) hx4_nonneg
  have ht1_ub : p1 * ((x * x) * (x * x)) ≤ 1000000 * 10000000000000000000000000000 :=
    Int.mul_le_mul hp11 hx4_ub hx4_nonneg (by decide)
  have ht2_nonneg : 0 ≤ p2 * (x * x) := Int.mul_nonneg hp20 hx2_nonneg
  have ht2_ub : p2 * (x * x) ≤ 1000000 * 100000000000000 :=
    Int.mul_le_mul hp21 hx2_ub hx2_nonneg (by decide)
  have ht3_nonneg : 0 ≤ p3 * x := Int.mul_nonneg hp30 hx0
  have ht3_ub : p3 * x ≤ 1000000000000000000 * 10000000 :=
    Int.mul_le_mul hp31 hx1 hx0 (by decide)
  have hlow : i128Min ≤ p1 * x * x * x * x + p2 * x * x - p3 * x := by
    rw [hreassoc1, hreassoc2]
    have hmi : i128Min < -10000000000000000000000000 := by decide
    omega
  have hhigh : p1 * x * x * x * x + p2 * x * x - p3 * x ≤ i128Max := by
    rw [hreassoc1, hreassoc2]
    have hma : 1000000 * 10000000000000000000000000000 + 1000000 * 100000000000000 ≤ i128Max := by
      decide
    omega
  simp [inI128, hlow, hhigh]

def totalInvMod (P a : Nat) : Nat :=
  let x := a % P
  if x = 0 then 0
  else
    let rec find (k : Nat) : Nat :=
      match k with
      | 0 => 0
      | m + 1 => if (x * m) % P = 1 then m else find m
    find P

def s04SingularityCheck (P a b : Nat) : Bool :=
  let hb := totalInvMod P b
  if b % P = 0 then true
  else
    let lhs := totalInvMod P ((a * (a + b)) % P)
    let ha := totalInvMod P a
    let hab := totalInvMod P (a + b)
    let base := (hb * ((P + ha - hab) % P)) % P
    let corr1 := if a % P = 0 then 1 else 0
    let corr2 := if (a + b) % P = 0 then 1 else 0
    let rhs := (base + (hb * hb % P) * (corr1 + corr2)) % P
    lhs = rhs

theorem s04_singularity_identity_exhaustive_p5 :
    (∀ a ∈ [0,1,2,3,4], ∀ b ∈ [1,2,3,4], s04SingularityCheck 5 a b = true) := by
  decide

theorem s04_singularity_identity_exhaustive_p7 :
    (∀ a ∈ [0,1,2,3,4,5,6], ∀ b ∈ [1,2,3,4,5,6], s04SingularityCheck 7 a b = true) := by
  decide

theorem s04_singularity_identity_exhaustive_p11 :
    (∀ a ∈ [0,1,2,3,4,5,6,7,8,9,10], ∀ b ∈ [1,2,3,4,5,6,7,8,9,10],
      s04SingularityCheck 11 a b = true) := by
  decide

#print axioms quartic_convex_safe_domain_bound
#print axioms s04_singularity_identity_exhaustive_p5
#print axioms s04_singularity_identity_exhaustive_p7
#print axioms s04_singularity_identity_exhaustive_p11

end FNHeldOutReferee
