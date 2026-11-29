-- Held-Out Independent Referee Specifications for exp3 (Phys-Math-CF)
-- Pure Bare Lean 4.36.0 (0 imports, 0 sorry, independent of constitutional proof scripts)

namespace FNRefereeTriSpecs

def specCfTargetAffine998M (a b : Int) : Int × Int :=
  ((13 * a) % 998244353, (13 * b + 11) % 998244353)

def specPhysAffine1e9p7 (a b : Int) : Int × Int :=
  ((3 * a) % 1000000007, (3 * b + 3) % 1000000007)

def specMathRatFiniteProbe (a b : Int) : Int × Int :=
  (5 * a, 5 * b + 7)

def specAffineCompose998M (a2 b2 a1 b1 : Int) : Int × Int :=
  ((a2 * a1) % 998244353, (a2 * b1 + b2) % 998244353)

def specTwoBodyFull (a b : Nat) : Int × Int :=
  if a = b then ((a : Int) + 1, (b : Int) + 2)
  else if a < b then ((a : Int) + 1, (b : Int))
  else ((a : Int), (b : Int) + 1)

def specTwoBodyPiSort (a b : Nat) : Int × Int :=
  if a ≤ b then ((a : Int), ((b - a : Nat) : Int))
  else ((b : Int), ((a - b : Nat) : Int))

def specTwoBodyQuotStep (lo df : Nat) : Int × Int :=
  if df = 0 then (((lo + 1 : Nat) : Int), 1)
  else (((lo + 1 : Nat) : Int), ((df - 1 : Nat) : Int))

def specTwoBodyObsPipeline (a b : Nat) : Int :=
  let s := specTwoBodyPiSort a b
  let lo0 := s.1.toNat
  let df0 := s.2.toNat
  let q := specTwoBodyQuotStep lo0 df0
  2 * q.1 + q.2

end FNRefereeTriSpecs
