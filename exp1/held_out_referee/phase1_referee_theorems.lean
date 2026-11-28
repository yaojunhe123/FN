/-
  FN-v2.3-Final Phase I Held-Out Referee Algebraic & Safety Verification Theorems
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
  Learners are strictly forbidden from reading or importing this file.
-/

namespace FNPhase1Referee

-- 1. S06 Open-Dimension Quotient Algebra vs 2x2 Matrix Multiplication:
-- Proves 8-mul Matrix2x2, 6-mul Quotient2, and 5-mul Reorganized Quotient2 compute IDENTICAL algebra!
structure Mat2x2 where
  a00 : Int
  a01 : Int
  a10 : Int
  a11 : Int
  deriving DecidableEq, Repr

structure Quot2 where
  q0 : Int
  q1 : Int
  deriving DecidableEq, Repr

def embedQuot (p1 p2 : Int) (x : Quot2) : Mat2x2 :=
  { a00 := x.q0 + p1 * x.q1, a01 := x.q1, a10 := p2 * x.q1, a11 := x.q0 }

def matMul (x y : Mat2x2) : Mat2x2 :=
  { a00 := x.a00 * y.a00 + x.a01 * y.a10
    a01 := x.a00 * y.a01 + x.a01 * y.a11
    a10 := x.a10 * y.a00 + x.a11 * y.a10
    a11 := x.a10 * y.a01 + x.a11 * y.a11 }

def quotMulDirect6 (p1 p2 : Int) (x y : Quot2) : Quot2 :=
  let bd := x.q1 * y.q1
  { q0 := x.q0 * y.q0 + p2 * bd
    q1 := x.q0 * y.q1 + x.q1 * y.q0 + p1 * bd }

def quotMulReorg5 (p1 p2 : Int) (x y : Quot2) : Quot2 :=
  let m0 := x.q0 * y.q0
  let m1 := x.q1 * y.q1
  let m2 := (x.q0 + x.q1) * (y.q0 + y.q1)
  { q0 := m0 + p2 * m1
    q1 := m2 - m0 + (p1 - 1) * m1 }

theorem quot2_five_mul_eq_six_mul (p1 p2 : Int) (x y : Quot2) :
    quotMulReorg5 p1 p2 x y = quotMulDirect6 p1 p2 x y := by
  unfold quotMulReorg5 quotMulDirect6
  simp only
  have hexp : (x.q0 + x.q1) * (y.q0 + y.q1) =
      x.q0 * y.q0 + x.q0 * y.q1 + x.q1 * y.q0 + x.q1 * y.q1 := by
    rw [Int.add_mul, Int.mul_add, Int.mul_add]
    omega
  have hsub : (p1 - 1) * (x.q1 * y.q1) = p1 * (x.q1 * y.q1) - x.q1 * y.q1 := by
    rw [Int.sub_mul, Int.one_mul]
  rw [hexp, hsub]
  congr 1
  omega

theorem quot2_homomorphism_eq_mat2x2 (p1 p2 : Int) (x y : Quot2) :
    embedQuot p1 p2 (quotMulDirect6 p1 p2 x y) =
      matMul (embedQuot p1 p2 x) (embedQuot p1 p2 y) := by
  unfold embedQuot quotMulDirect6 matMul
  simp only
  have h1 : (x.q0 + p1 * x.q1) * (y.q0 + p1 * y.q1) =
      x.q0 * y.q0 + p1 * (x.q0 * y.q1) + p1 * (x.q1 * y.q0) + p1 * (p1 * (x.q1 * y.q1)) := by
    rw [Int.add_mul, Int.mul_add, Int.mul_add]
    have ha1 : x.q0 * (p1 * y.q1) = p1 * (x.q0 * y.q1) := by
      rw [← Int.mul_assoc, Int.mul_comm x.q0 p1, Int.mul_assoc]
    have ha2 : p1 * x.q1 * y.q0 = p1 * (x.q1 * y.q0) := Int.mul_assoc _ _ _
    have ha3 : p1 * x.q1 * (p1 * y.q1) = p1 * (p1 * (x.q1 * y.q1)) := by
      rw [Int.mul_assoc p1 x.q1 (p1 * y.q1), ← Int.mul_assoc x.q1 p1 y.q1,
          Int.mul_comm x.q1 p1, Int.mul_assoc p1 x.q1 y.q1]
    omega
  have h2 : p1 * (x.q0 * y.q1 + x.q1 * y.q0 + p1 * (x.q1 * y.q1)) =
      p1 * (x.q0 * y.q1) + p1 * (x.q1 * y.q0) + p1 * (p1 * (x.q1 * y.q1)) := by
    rw [Int.mul_add, Int.mul_add]
  have h3 : (x.q0 + p1 * x.q1) * y.q1 = x.q0 * y.q1 + p1 * (x.q1 * y.q1) := by
    rw [Int.add_mul, Int.mul_assoc]
  have h4 : p2 * x.q1 * (y.q0 + p1 * y.q1) =
      p2 * (x.q1 * y.q0) + p2 * (p1 * (x.q1 * y.q1)) := by
    rw [Int.mul_add, Int.mul_assoc p2 x.q1 y.q0, Int.mul_assoc p2 x.q1 (p1 * y.q1),
        ← Int.mul_assoc x.q1 p1 y.q1, Int.mul_comm x.q1 p1, Int.mul_assoc p1 x.q1 y.q1]
  have h5 : x.q0 * (p2 * y.q1) = p2 * (x.q0 * y.q1) := by
    rw [← Int.mul_assoc, Int.mul_comm x.q0 p2, Int.mul_assoc]
  have h6 : p2 * (x.q0 * y.q1 + x.q1 * y.q0 + p1 * (x.q1 * y.q1)) =
      p2 * (x.q0 * y.q1) + p2 * (x.q1 * y.q0) + p2 * (p1 * (x.q1 * y.q1)) := by
    rw [Int.mul_add, Int.mul_add]
  have h7 : p2 * x.q1 * y.q1 = p2 * (x.q1 * y.q1) := Int.mul_assoc _ _ _
  have h8 : x.q1 * (p2 * y.q1) = p2 * (x.q1 * y.q1) := by
    rw [← Int.mul_assoc, Int.mul_comm x.q1 p2, Int.mul_assoc]
  have h9 : x.q1 * (y.q0 + p1 * y.q1) = x.q1 * y.q0 + p1 * (x.q1 * y.q1) := by
    rw [Int.mul_add, ← Int.mul_assoc, Int.mul_comm x.q1 p1, Int.mul_assoc]
  congr 1 <;> omega

-- 2. S04 Exact Cycle Periodicity Identity (Exhaustive p=11 verification)
def totalInvMod11 (a : Nat) : Nat :=
  let x := a % 11
  if x = 0 then 0
  else match x with
  | 1 => 1 | 2 => 6 | 3 => 4 | 4 => 3 | 5 => 9
  | 6 => 2 | 7 => 8 | 8 => 7 | 9 => 5 | _ => 10

def s04CycleSum11 : Nat :=
  [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10].foldl (fun acc r => (acc + totalInvMod11 (r * (r + 1))) % 11) 0

theorem s04_cycle_sum_mod11_eq_2 : s04CycleSum11 = 2 := by decide

-- 3. U01 Discrete Convex Argmin Verification on x^4 + x^2 - 200*x
theorem u01_quartic_global_min (x : Int) (hx : 0 ≤ x) :
    4 * 4 * 4 * 4 + 4 * 4 - 200 * 4 ≤ x * x * x * x + x * x - 200 * x := by
  by_cases h4 : x ≤ 4
  · have hc : x = 0 ∨ x = 1 ∨ x = 2 ∨ x = 3 ∨ x = 4 := by omega
    rcases hc with rfl | rfl | rfl | rfl | rfl <;> decide
  · by_cases h5 : x = 5
    · subst h5; decide
    · have hx6 : 6 ≤ x := by omega
      have hsq : 36 ≤ x * x := Int.mul_le_mul hx6 hx6 (by decide) (by omega)
      have hcb : 216 ≤ x * x * x := by
        have hm := Int.mul_le_mul hsq hx6 (by decide) (by omega)
        omega
      have hpos : 0 ≤ x * (x * x * x - 200) := Int.mul_nonneg (by omega) (by omega)
      have hsplit : x * (x * x * x - 200) = x * x * x * x - 200 * x := by
        rw [Int.mul_sub, Int.mul_comm x 200]
        congr 1; simp [Int.mul_assoc]
      omega

#print axioms quot2_five_mul_eq_six_mul
#print axioms quot2_homomorphism_eq_mat2x2
#print axioms s04_cycle_sum_mod11_eq_2
#print axioms u01_quartic_global_min

end FNPhase1Referee
