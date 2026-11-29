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
