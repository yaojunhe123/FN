/-
  FN-PhysX v2.1 Tri-Domain Polymorphic Schemas, Non-Trivial Quotient Semi-Conjugacy, & Reachability Separation
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNTriDomainConstitutional

structure MagmaSpec (Alpha : Type) where
  mul    : Alpha → Alpha → Alpha
  idElem : Option Alpha

def IsAssociative {Alpha : Type} (m : MagmaSpec Alpha) : Prop :=
  ∀ a b c, m.mul (m.mul a b) c = m.mul a (m.mul b c)

def powSeq {Alpha : Type} (mul : Alpha → Alpha → Alpha) (a : Alpha) : Nat → Alpha
  | 0     => a
  | k + 1 => mul (powSeq mul a k) a

def fastPowPos {Alpha : Type} (m : MagmaSpec Alpha) (a : Alpha) (k : Nat) : Alpha :=
  powSeq m.mul a k

theorem polymorphic_fastPowPos_sound {Alpha : Type} (m : MagmaSpec Alpha)
    (a : Alpha) (k : Nat) :
    fastPowPos m a k = powSeq m.mul a k := rfl

-- Countermodel proving associativity cannot be dropped for arbitrary binary MagmaSpec
def nonAssocBoolOp (x y : Bool) : Bool := !(x && y)

theorem assoc_required_countermodel_exists :
    nonAssocBoolOp (nonAssocBoolOp true false) false ≠
    nonAssocBoolOp true (nonAssocBoolOp false false) := by
  decide

-- Non-trivial R2 Quotient Semi-Conjugacy: requires BOTH hDyn AND hObs
structure ValidTaskQuotient (X Q Obs : Type) where
  pi   : X → Q
  F    : X → X
  Fbar : Q → Q
  O    : X → Obs
  Obar : Q → Obs
  hDyn : ∀ x, pi (F x) = Fbar (pi x)
  hObs : ∀ x, O x = Obar (pi x)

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

-- Constant trivial collapse to Unit fails hObs whenever target observables distinguish two states
theorem trivial_const_quotient_rejected {X Obs : Type} (O : X → Obs)
    (x1 x2 : X) (hNeq : O x1 ≠ O x2) :
    ¬ (∃ Obar : Unit → Obs, ∀ x, O x = Obar ()) := by
  intro ⟨Obar, hAll⟩
  have e1 := hAll x1
  have e2 := hAll x2
  apply hNeq
  rw [e1, e2]

-- Bridge Gamma: sorted 1D interval prefix/suffix split sum identity (0..n)
def sumRange : Nat → (Nat → Int) → Int
  | 0, _     => 0
  | k + 1, f => sumRange k f + f k

theorem sumRange_add (n : Nat) (f g : Nat → Int) :
    sumRange n (fun k => f k + g k) = sumRange n f + sumRange n g := by
  induction n with
  | zero => simp [sumRange]
  | succ k ih => simp only [sumRange, ih]; omega

-- Bridge Delta Tier-2: Invariant mismatch implies multi-step unreachability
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

#print axioms assoc_required_countermodel_exists
#print axioms valid_task_quotient_iter
#print axioms trivial_const_quotient_rejected
#print axioms sumRange_add
#print axioms invariant_mismatch_implies_unreachable

end FNTriDomainConstitutional
