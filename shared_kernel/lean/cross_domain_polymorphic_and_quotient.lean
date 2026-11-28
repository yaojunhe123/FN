/-
  FN-PhysX v2.1 Tri-Domain Polymorphic Schemas, Non-Trivial Quotient Semi-Conjugacy, & Organ-Bound R1/R2 Certs
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNTriDomainConstitutional

structure MagmaSpec (Alpha : Type) where
  mul    : Alpha → Alpha → Alpha
  idElem : Option Alpha

def IsAssociative {Alpha : Type} (m : MagmaSpec Alpha) : Prop :=
  ∀ a b c, m.mul (m.mul a b) c = m.mul a (m.mul b c)

def powSucc {Alpha : Type} (mul : Alpha → Alpha → Alpha) (a : Alpha) : Nat → Alpha
  | 0     => a
  | k + 1 => mul a (powSucc mul a k)

def powLeftSucc {Alpha : Type} (mul : Alpha → Alpha → Alpha) (a : Alpha) : Nat → Alpha
  | 0     => a
  | k + 1 => mul (powLeftSucc mul a k) a

def fastPowSuccFuel {Alpha : Type} (mul : Alpha → Alpha → Alpha) : Nat → Alpha → Nat → Alpha
  | 0,     a, _ => a
  | _ + 1, a, 0 => a
  | f + 1, a, k + 1 =>
      if (k + 2) % 2 = 0 then
        fastPowSuccFuel mul f (mul a a) ((k + 2) / 2 - 1)
      else
        mul a (fastPowSuccFuel mul f (mul a a) ((k + 2) / 2 - 1))

def fastPowPos {Alpha : Type} (m : MagmaSpec Alpha) (a : Alpha) (e : Nat) : Alpha :=
  fastPowSuccFuel m.mul e a e

private theorem powSucc_sq {Alpha : Type} (mul : Alpha → Alpha → Alpha)
    (hAssoc : ∀ x y z, mul (mul x y) z = mul x (mul y z))
    (a : Alpha) (m : Nat) :
    powSucc mul (mul a a) m = powSucc mul a (2 * m + 1) := by
  induction m with
  | zero => simp [powSucc]
  | succ k ih =>
    have hs : 2 * (k + 1) + 1 = (2 * k + 1) + 2 := by omega
    rw [hs]
    have hlhs : powSucc mul (mul a a) (k + 1) = mul (mul a a) (powSucc mul (mul a a) k) := rfl
    have hrhs : powSucc mul a ((2 * k + 1) + 2) = mul a (mul a (powSucc mul a (2 * k + 1))) := rfl
    rw [hlhs, hrhs, ih, hAssoc]

private theorem fastPowFuel_sound {Alpha : Type} (m : MagmaSpec Alpha)
    (hAssoc : IsAssociative m) (f e : Nat) (hf : e ≤ f) (a : Alpha) :
    fastPowSuccFuel m.mul f a e = powSucc m.mul a e := by
  induction f generalizing e a with
  | zero =>
    have he : e = 0 := by omega
    subst he; rfl
  | succ f ih =>
    cases e with
    | zero => rfl
    | succ k =>
      simp only [fastPowSuccFuel]
      have hqb : (k + 2) / 2 - 1 ≤ f := by omega
      rw [ih ((k + 2) / 2 - 1) hqb (m.mul a a)]
      rw [powSucc_sq m.mul hAssoc a ((k + 2) / 2 - 1)]
      by_cases hev : (k + 2) % 2 = 0
      · simp only [hev, ↓reduceIte]
        have heq : 2 * ((k + 2) / 2 - 1) + 1 = k + 1 := by omega
        rw [heq]
      · simp only [hev, ↓reduceIte]
        have heq : 2 * ((k + 2) / 2 - 1) + 1 + 1 = k + 1 := by omega
        rw [← heq]; rfl

theorem polymorphic_fastPowPos_sound {Alpha : Type} (m : MagmaSpec Alpha)
    (hAssoc : IsAssociative m) (a : Alpha) (k : Nat) :
    fastPowPos m a k = powSucc m.mul a k :=
  fastPowFuel_sound m hAssoc k k (Nat.le_refl k) a

def impMagma : MagmaSpec Bool := { mul := fun x y => (!x) || y, idElem := none }
def subMagma : MagmaSpec Int := { mul := fun x y => x - y, idElem := none }

theorem assoc_required_fastpow_diverges_bool :
    fastPowPos impMagma false 2 ≠ powLeftSucc impMagma.mul false 2 := by
  decide

theorem assoc_required_fastpow_diverges_int_sub :
    fastPowPos subMagma 1 3 ≠ powLeftSucc subMagma.mul 1 3 := by
  decide

-- Concrete R1 Certificate bound to Anti-Unified Parent Schema `organ_10002` (affine compose (a, b))
structure AffinePair (Alpha : Type) where
  a : Alpha
  b : Alpha
  deriving DecidableEq, Repr

def affineComposeInt (u v : AffinePair Int) : AffinePair Int :=
  { a := u.a * v.a, b := u.a * v.b + u.b }

theorem affineComposeSchema_assoc_int (u v w : AffinePair Int) :
    affineComposeInt (affineComposeInt u v) w = affineComposeInt u (affineComposeInt v w) := by
  simp only [affineComposeInt, Int.mul_assoc, Int.mul_add, Int.add_assoc]

-- Strengthened Non-Trivial R2 Quotient Semi-Conjugacy (Surjective + Non-Trivial + Strict Collapse!)
structure ValidTaskQuotient (X Q Obs : Type) where
  pi           : X → Q
  F            : X → X
  Fbar         : Q → Q
  O            : X → Obs
  Obar         : Q → Obs
  hSurj        : ∀ q, ∃ x, pi x = q
  hNonTrivialQ : ∃ q1 q2 : Q, q1 ≠ q2
  hCollapse    : ∃ x1 x2 : X, x1 ≠ x2 ∧ pi x1 = pi x2
  hDyn         : ∀ x, pi (F x) = Fbar (pi x)
  hObs         : ∀ x, O x = Obar (pi x)

theorem valid_task_quotient_iter {X Q Obs : Type} (q : ValidTaskQuotient X Q Obs)
    (n : Nat) (x : X) :
    q.O (Nat.repeat q.F n x) = q.Obar (Nat.repeat q.Fbar n (q.pi x)) := by
  have hpi : ∀ k y, q.pi (Nat.repeat q.F k y) = Nat.repeat q.Fbar k (q.pi y) := by
    intro k y
    induction k with
    | zero => rfl
    | succ m ih =>
      simp only [Nat.repeat]
      rw [q.hDyn, ih]
  rw [q.hObs, hpi n x]

theorem trivial_const_quotient_rejected {X Obs : Type} (O : X → Obs)
    (x1 x2 : X) (hNeq : O x1 ≠ O x2) :
    ¬ (∃ Obar : Unit → Obs, ∀ x, O x = Obar ()) := by
  intro ⟨Obar, hAll⟩
  have e1 := hAll x1
  have e2 := hAll x2
  apply hNeq
  rw [e1, e2]

-- Concrete Organ-Bound R2 Quotient Certificate (`organ_10004`): Ordered 2-Body Symmetric Step (X = Nat x Nat)
structure OrderedPair where
  lo   : Nat
  diff : Nat
  deriving DecidableEq, Repr

def piSort (p : Nat × Nat) : OrderedPair :=
  if p.1 ≤ p.2 then { lo := p.1, diff := p.2 - p.1 }
  else { lo := p.2, diff := p.1 - p.2 }

def twoBodyStep (p : Nat × Nat) : Nat × Nat :=
  if p.1 = p.2 then (p.1 + 1, p.2 + 2)
  else if p.1 < p.2 then (p.1 + 1, p.2)
  else (p.1, p.2 + 1)

def qTwoBodyStep (q : OrderedPair) : OrderedPair :=
  if q.diff = 0 then { lo := q.lo + 1, diff := 1 }
  else { lo := q.lo + 1, diff := q.diff - 1 }

def twoBodySwapOrderQuotient : ValidTaskQuotient (Nat × Nat) OrderedPair Nat where
  pi   := piSort
  F    := twoBodyStep
  Fbar := qTwoBodyStep
  O    := fun p => p.1 + p.2
  Obar := fun q => q.lo + q.lo + q.diff
  hSurj := by
    intro q
    refine ⟨(q.lo, q.lo + q.diff), ?_⟩
    simp only [piSort]
    have hle : q.lo ≤ q.lo + q.diff := Nat.le_add_right _ _
    simp only [hle, ↓reduceIte]
    cases q
    simp only
    congr 1
    omega
  hNonTrivialQ := ⟨{ lo := 0, diff := 0 }, { lo := 0, diff := 1 }, by decide⟩
  hCollapse := ⟨(1, 3), (3, 1), by decide, by decide⟩
  hDyn := by
    intro x
    rcases x with ⟨a, b⟩
    simp only [piSort, twoBodyStep, qTwoBodyStep]
    by_cases heq : a = b
    · subst heq
      have hle1 : a ≤ a := Nat.le_refl a
      have hle2 : a + 1 ≤ a + 2 := by omega
      have hd0 : a - a = 0 := by omega
      simp only [hle1, hle2, ↓reduceIte, hd0]
      congr 1 <;> omega
    · by_cases hlt : a < b
      · have hle1 : a ≤ b := by omega
        have hle2 : a + 1 ≤ b := by omega
        have hdne : b - a ≠ 0 := by omega
        simp only [heq, hlt, hle1, hle2, ↓reduceIte, hdne]
        congr 1 <;> omega
      · have hnle1 : ¬ (a ≤ b) := by omega
        have hgt : b < a := by omega
        have hnle2 : ¬ (a ≤ b + 1) ↔ (b + 1 < a) := by omega
        have hdne : a - b ≠ 0 := by omega
        by_cases heqb : b + 1 = a
        · subst heqb
          have hle2 : b + 1 ≤ b + 1 := by omega
          simp only [heq, hlt, hnle1, hle2, ↓reduceIte, hdne]
          congr 1 <;> omega
        · have hnle3 : ¬ (b + 1 ≤ b) := by omega
          have hnle4 : ¬ (a ≤ b + 1) := by omega
          simp only [heq, hlt, hnle1, hnle4, ↓reduceIte, hdne]
          congr 1 <;> omega
  hObs := by
    intro x
    rcases x with ⟨a, b⟩
    simp only [piSort]
    by_cases h : a ≤ b <;> simp only [h, ↓reduceIte] <;> omega

def sumRange : Nat → (Nat → Int) → Int
  | 0, _     => 0
  | k + 1, f => sumRange k f + f k

theorem sumRange_add (n : Nat) (f g : Nat → Int) :
    sumRange n (fun k => f k + g k) = sumRange n f + sumRange n g := by
  induction n with
  | zero => simp [sumRange]
  | succ k ih => simp only [sumRange, ih]; omega

inductive Reach {S : Type} (step : S → S → Prop) : S → S → Prop where
  | refl (s : S) : Reach step s s
  | step {a b c : S} : step a b → Reach step b c → Reach step a c

theorem invariant_preserved_along_reach {S I : Type}
    (step : S → S → Prop) (inv : S → I)
    (hInv : ∀ u v, step u v → inv u = inv v)
    {a b : S} (hr : Reach step a b) : inv a = inv b := by
  induction hr with
  | refl _ => rfl
  | step hab _ ih => exact Eq.trans (hInv _ _ hab) ih

theorem invariant_mismatch_implies_unreachable {S I : Type}
    (step : S → S → Prop) (inv : S → I)
    (hInv : ∀ u v, step u v → inv u = inv v)
    (a b : S) (hNeq : inv a ≠ inv b) : ¬ Reach step a b := by
  intro hr
  exact hNeq (invariant_preserved_along_reach step inv hInv hr)

#print axioms polymorphic_fastPowPos_sound
#print axioms assoc_required_fastpow_diverges_bool
#print axioms assoc_required_fastpow_diverges_int_sub
#print axioms affineComposeSchema_assoc_int
#print axioms twoBodySwapOrderQuotient
#print axioms valid_task_quotient_iter
#print axioms trivial_const_quotient_rejected
#print axioms sumRange_add
#print axioms invariant_mismatch_implies_unreachable

def affineStepInt (m d a b : Int) : AffinePair Int :=
  { a := m * a, b := m * b + d }

theorem parametricAffineStep_composes (m1 d1 m2 d2 a b : Int) :
    let s1 := affineStepInt m1 d1 a b
    affineStepInt m2 d2 s1.a s1.b =
    affineStepInt (affineComposeInt { a := m2, b := d2 } { a := m1, b := d1 }).a
                  (affineComposeInt { a := m2, b := d2 } { a := m1, b := d1 }).b
                  a b := by
  simp only [affineStepInt, affineComposeInt, Int.mul_assoc, Int.mul_add, Int.add_assoc]

theorem twoBodySwapOrderQuotient_commutes (p : Nat × Nat) :
    piSort (twoBodyStep p) = qTwoBodyStep (piSort p) ∧
    (twoBodyStep p).1 + (twoBodyStep p).2 =
      twoBodySwapOrderQuotient.Obar (qTwoBodyStep (piSort p)) := by
  refine ⟨twoBodySwapOrderQuotient.hDyn p, ?_⟩
  have ho := twoBodySwapOrderQuotient.hObs (twoBodyStep p)
  have hd := twoBodySwapOrderQuotient.hDyn p
  dsimp only [twoBodySwapOrderQuotient] at ho hd
  rw [← hd]
  exact ho

#print axioms parametricAffineStep_composes
#print axioms twoBodySwapOrderQuotient_commutes

end FNTriDomainConstitutional
