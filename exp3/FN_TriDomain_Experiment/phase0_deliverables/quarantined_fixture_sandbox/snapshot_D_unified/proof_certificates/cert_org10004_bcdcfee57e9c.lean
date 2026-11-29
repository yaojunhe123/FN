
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


end FNTriDomainConstitutional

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

def _authority_ast_sha256 : String := "bcdcfee57e9ca754abd28a30fb3e8eb8e7d3ba0dc59bdcbd3b166a283756642b"
def _authority_task_spec_id : String := "EXP3_TASK7_TWOBODY_OBS_PIPELINE"
def _authority_spec_sha256 : String := "96649a788d0e1c4a5b878e6a4f1ff97c766f7e8040287b6408b94588b6506eb3"

def org_10000 : LiveProg :=
  { defaultMod := 1000000007, root := 8, nodes := [
      { op := 1, subop := 0, car := 1, modM := 1000000007, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 1, modM := 1000000007, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 1, modM := 1000000007, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 1, modM := 1000000007, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 1, modM := 1000000007, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 6, c1 := 4, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 5, c1 := 7, c2 := -1, c3 := -1 }
    ] }

def org_10001 : LiveProg :=
  { defaultMod := 0, root := 8, nodes := [
      { op := 1, subop := 0, car := 2, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 2, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 2, modM := 0, imm := (5 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 2, modM := 0, imm := (5 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 2, modM := 0, imm := (7 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 2, modM := 0, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 2, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 2, modM := 0, imm := (0 : Int), c0 := 6, c1 := 4, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 2, modM := 0, imm := (0 : Int), c0 := 5, c1 := 7, c2 := -1, c3 := -1 }
    ] }

def org_10002 : LiveProg :=
  { defaultMod := 0, root := 8, nodes := [
      { op := 1, subop := 0, car := 4, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 200, car := 4, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 4, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 4, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 200, car := 4, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 4, modM := 0, imm := (0 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 },
      { op := 1, subop := 201, car := 4, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 4, modM := 0, imm := (0 : Int), c0 := 5, c1 := 6, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 4, modM := 0, imm := (0 : Int), c0 := 2, c1 := 7, c2 := -1, c3 := -1 }
    ] }

def org_10005 : LiveProg :=
  { defaultMod := 998244353, root := 7, nodes := [
      { op := 1, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 3, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := 5, c1 := 1, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 4, c1 := 6, c2 := -1, c3 := -1 }
    ] }

def org_10003 : LiveProg :=
  { defaultMod := 998244353, root := 8, nodes := [
      { op := 1, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 1, modM := 998244353, imm := (13 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 1, modM := 998244353, imm := (13 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 1, modM := 998244353, imm := (11 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := 5, c1 := 6, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 2, c1 := 7, c2 := -1, c3 := -1 }
    ] }

def org_10006 : LiveProg :=
  { defaultMod := 0, root := 13, nodes := [
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (2 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 2, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 },
      { op := 3, subop := 10, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 3, subop := 8, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 6, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 1, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 5, c2 := -1, c3 := -1 },
      { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 8, c1 := 10, c2 := 11, c3 := -1 },
      { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 7, c1 := 9, c2 := 12, c3 := -1 }
    ] }

def org_10007 : LiveProg :=
  { defaultMod := 0, root := 7, nodes := [
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 9, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 0, c2 := -1, c3 := -1 },
      { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 4, c2 := -1, c3 := -1 },
      { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 5, c2 := 6, c3 := -1 }
    ] }

def org_10008 : LiveProg :=
  { defaultMod := 0, root := 9, nodes := [
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 10, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 2, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 },
      { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := 3, c2 := -1, c3 := -1 },
      { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := 6, c2 := -1, c3 := -1 },
      { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 7, c2 := 8, c3 := -1 }
    ] }

def org_10004 : LiveProg :=
  { defaultMod := 0, root := 10, nodes := [
      { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 10, subop := 2, car := 0, modM := 0, imm := (10007 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 },
      { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 },
      { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 },
      { op := 10, subop := 2, car := 0, modM := 0, imm := (10008 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 },
      { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := -1, c2 := -1, c3 := -1 },
      { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := -1, c2 := -1, c3 := -1 },
      { op := 0, subop := 0, car := 0, modM := 0, imm := (2 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 8, c1 := 6, c2 := -1, c3 := -1 },
      { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 9, c1 := 7, c2 := -1, c3 := -1 }
    ] }

def liveOrganTable : List (Nat × LiveProg) := [
  (10000, org_10000),
  (10001, org_10001),
  (10002, org_10002),
  (10005, org_10005),
  (10003, org_10003),
  (10006, org_10006),
  (10007, org_10007),
  (10008, org_10008),
  (10004, org_10004)
]
end FNAuthorityTrusted

-- === UNTRUSTED_PROOF_BODY_BEGIN ===
namespace FNUntrustedCertProof
open FNAuthorityTrusted
open FNColdLiveVerify

theorem pisort_gen {organs : List (Nat × LiveProg)} (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000)
    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (a : Int)) (hs1 : slots 1 = mkI (b : Int)) (f : Nat) :
    evalNodeLive organs org_10007 7 slots (f + 4) =
      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),
             l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
  simp only [FNTriDomainConstitutional.piSort]
  have h0a : evalNodeLive organs org_10007 0 slots (f + 2) = some (mkI (a : Int)) := by
    rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
  have h1a : evalNodeLive organs org_10007 1 slots (f + 2) = some (mkI (b : Int)) := by
    rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
  have h0b : evalNodeLive organs org_10007 0 slots (f + 1) = some (mkI (a : Int)) := by
    rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
  have h1b : evalNodeLive organs org_10007 1 slots (f + 1) = some (mkI (b : Int)) := by
    rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
  have h2 : evalNodeLive organs org_10007 2 slots (f + 3) = some (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)) := by
    rw [evalNode_alu2_clean 2 9 0 0 0 1 (nd := { op := 3, subop := 9, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h0a h1a]
    exact evalAlu_i128_le
  by_cases h1 : a ≤ b
  · have h1i : (a : Int) ≤ (b : Int) := by omega
    have ht : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, h1i]
    rw [evalNode_select_true_clean 7 2 5 (nd := { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 5, c2 := 6, c3 := -1 }) (by decide) rfl rfl rfl h2 ht]
    simp only [h1, ↓reduceIte]
    have h3 : evalNodeLive organs org_10007 3 slots (f + 2) = some (mkI (((b - a : Nat) : Int))) := by
      rw [evalNode_alu2_clean 3 1 0 0 1 0 (nd := { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 0, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h1b h0b]
      have hs : (b : Int) - (a : Int) = ((b - a : Nat) : Int) := by omega
      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (b : Int) - (a : Int)) (by omega) (by omega))
      rw [hs] at he; exact he
    exact evalNode_tuple2_clean 5 0 0 2 0 3 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h0a h3
  · have h1i : ¬ ((a : Int) ≤ (b : Int)) := by omega
    have hf : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, h1i]
    rw [evalNode_select_false_clean 7 2 6 (nd := { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 5, c2 := 6, c3 := -1 }) (by decide) rfl rfl rfl h2 hf]
    simp only [h1, ↓reduceIte]
    have h4 : evalNodeLive organs org_10007 4 slots (f + 2) = some (mkI (((a - b : Nat) : Int))) := by
      rw [evalNode_alu2_clean 4 1 0 0 0 1 (nd := { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h0b h1b]
      have hs : (a : Int) - (b : Int) = ((a - b : Nat) : Int) := by omega
      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (a : Int) - (b : Int)) (by omega) (by omega))
      rw [hs] at he; exact he
    exact evalNode_tuple2_clean 6 0 0 2 1 4 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 4, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h1a h4
theorem qstep_gen {organs : List (Nat × LiveProg)} (lo df : Nat) (hlo : lo ≤ 1000000001) (hdf : df ≤ 1000000001)
    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (lo : Int)) (hs1 : slots 1 = mkI (df : Int)) (f : Nat) :
    evalNodeLive organs org_10008 9 slots (f + 4) =
      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).lo : Int),
             l1 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
  simp only [FNTriDomainConstitutional.qTwoBodyStep]
  have h0a : evalNodeLive organs org_10008 0 slots (f + 1) = some (mkI (lo : Int)) := by
    rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
  have h1a : evalNodeLive organs org_10008 1 slots (f + 2) = some (mkI (df : Int)) := by
    rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
  have h1b : evalNodeLive organs org_10008 1 slots (f + 1) = some (mkI (df : Int)) := by
    rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
  have h2a : evalNodeLive organs org_10008 2 slots (f + 2) = some (mkI 0) :=
    evalNode_const_i128 2 0 (nd := { op := 0, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl
  have h3a : evalNodeLive organs org_10008 3 slots (f + 2) = some (mkI 1) :=
    evalNode_const_i128 3 1 (nd := { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl
  have h3b : evalNodeLive organs org_10008 3 slots (f + 1) = some (mkI 1) :=
    evalNode_const_i128 3 1 (nd := { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl
  have h4 : evalNodeLive organs org_10008 4 slots (f + 3) = some (mkI (if (df : Int) = 0 then 1 else 0)) := by
    rw [evalNode_alu2_clean 4 10 0 0 1 2 (nd := { op := 3, subop := 10, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 2, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h1a h2a]
    exact evalAlu_i128_eq
  have h5 : evalNodeLive organs org_10008 5 slots (f + 2) = some (mkI ((lo + 1 : Nat) : Int)) := by
    rw [evalNode_alu2_clean 5 0 0 0 0 3 (nd := { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h0a h3b]
    have hs : (lo : Int) + 1 = ((lo + 1 : Nat) : Int) := by omega
    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (lo : Int) + 1) (by omega) (by omega))
    rw [hs] at he; exact he
  by_cases h0 : df = 0
  · have ht : (mkI (if (df : Int) = 0 then 1 else 0)).l0 ≠ 0 := by simp [mkI, h0]
    rw [evalNode_select_true_clean 9 4 7 (nd := { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 7, c2 := 8, c3 := -1 }) (by decide) rfl rfl rfl h4 ht]
    simp only [h0, ↓reduceIte]
    exact evalNode_tuple2_clean 7 0 0 2 5 3 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := 3, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h5 h3a
  · have hf : (mkI (if (df : Int) = 0 then 1 else 0)).l0 = 0 := by simp [mkI, h0]
    rw [evalNode_select_false_clean 9 4 8 (nd := { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 7, c2 := 8, c3 := -1 }) (by decide) rfl rfl rfl h4 hf]
    simp only [h0, ↓reduceIte]
    have h6 : evalNodeLive organs org_10008 6 slots (f + 2) = some (mkI ((df - 1 : Nat) : Int)) := by
      rw [evalNode_alu2_clean 6 1 0 0 1 3 (nd := { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h1b h3b]
      have hs : (df : Int) - 1 = ((df - 1 : Nat) : Int) := by omega
      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (df : Int) - 1) (by omega) (by omega))
      rw [hs] at he; exact he
    exact evalNode_tuple2_clean 8 0 0 2 5 6 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := 6, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h5 h6
theorem _authority_sig_bind (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000) :
    runLiveWithBudget liveOrganTable org_10004 [mkI (a : Int), mkI (b : Int)] 12 128 =
      some (mkI (FNRefereeTriSpecs.specTwoBodyObsPipeline a b)) := by
  have h_val : runLive liveOrganTable org_10004 [mkI (a : Int), mkI (b : Int)] 12 =
      some (mkI (((FNTriDomainConstitutional.twoBodySwapOrderQuotient.Obar (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))) : Nat) : Int))) := by
    dsimp only [FNTriDomainConstitutional.twoBodySwapOrderQuotient]
    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0
    have hs0 : sl 0 = mkI (a : Int) := rfl
    have hs1 : sl 1 = mkI (b : Int) := rfl
    rw [runLive_2 (r := 10) (f := 4) (k := 8) rfl rfl]
    have hpi_lo_b : (FNTriDomainConstitutional.piSort (a, b)).lo ≤ 1000000000 := by
      simp only [FNTriDomainConstitutional.piSort]; split <;> dsimp only <;> omega
    have hpi_df_b : (FNTriDomainConstitutional.piSort (a, b)).diff ≤ 1000000000 := by
      simp only [FNTriDomainConstitutional.piSort]; split <;> dsimp only <;> omega
    have hn7 : evalNodeLive liveOrganTable org_10004 7 sl 11 = some (mkI ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int)) := by
      have hn5c : evalNodeLive liveOrganTable org_10004 5 sl 10 =
          some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int),
                 l1 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
        have hn3c : evalNodeLive liveOrganTable org_10004 3 sl 9 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int)) := by
          have hn2c : evalNodeLive liveOrganTable org_10004 2 sl 8 =
              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),
                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
            have hn0c : evalNodeLive liveOrganTable org_10004 0 sl 7 = some (mkI (a : Int)) := by
              rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
            have hn1c : evalNodeLive liveOrganTable org_10004 1 sl 7 = some (mkI (b : Int)) := by
              rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
            rw [evalNode_call2_clean 2 10007 0 1 (cp := org_10007) (nd := { op := 10, subop := 2, car := 0, modM := 0, imm := (10007 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]
            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 3
          rw [evalNode_proj_i128_clean 3 0 2 (nd := { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl
        have hn4c : evalNodeLive liveOrganTable org_10004 4 sl 9 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int)) := by
          have hn2c : evalNodeLive liveOrganTable org_10004 2 sl 8 =
              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),
                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
            have hn0c : evalNodeLive liveOrganTable org_10004 0 sl 7 = some (mkI (a : Int)) := by
              rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
            have hn1c : evalNodeLive liveOrganTable org_10004 1 sl 7 = some (mkI (b : Int)) := by
              rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
            rw [evalNode_call2_clean 2 10007 0 1 (cp := org_10007) (nd := { op := 10, subop := 2, car := 0, modM := 0, imm := (10007 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]
            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 3
          rw [evalNode_proj_i128_clean 4 1 2 (nd := { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl
        rw [evalNode_call2_clean 5 10008 3 4 (cp := org_10008) (nd := { op := 10, subop := 2, car := 0, modM := 0, imm := (10008 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn3c hn4c]
        exact qstep_gen _ _ (by omega) (by omega) (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 5
      rw [evalNode_proj_i128_clean 7 1 5 (nd := { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl hn5c rfl (by dsimp only; omega)]; rfl
    have hn6b : evalNodeLive liveOrganTable org_10004 6 sl 10 = some (mkI ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int)) := by
      have hn5c : evalNodeLive liveOrganTable org_10004 5 sl 9 =
          some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int),
                 l1 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
        have hn3c : evalNodeLive liveOrganTable org_10004 3 sl 8 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int)) := by
          have hn2c : evalNodeLive liveOrganTable org_10004 2 sl 7 =
              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),
                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
            have hn0c : evalNodeLive liveOrganTable org_10004 0 sl 6 = some (mkI (a : Int)) := by
              rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
            have hn1c : evalNodeLive liveOrganTable org_10004 1 sl 6 = some (mkI (b : Int)) := by
              rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
            rw [evalNode_call2_clean 2 10007 0 1 (cp := org_10007) (nd := { op := 10, subop := 2, car := 0, modM := 0, imm := (10007 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]
            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 2
          rw [evalNode_proj_i128_clean 3 0 2 (nd := { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl
        have hn4c : evalNodeLive liveOrganTable org_10004 4 sl 8 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int)) := by
          have hn2c : evalNodeLive liveOrganTable org_10004 2 sl 7 =
              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),
                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by
            have hn0c : evalNodeLive liveOrganTable org_10004 0 sl 6 = some (mkI (a : Int)) := by
              rw [evalNode_param_at 0 0 (nd := { op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs0]
            have hn1c : evalNodeLive liveOrganTable org_10004 1 sl 6 = some (mkI (b : Int)) := by
              rw [evalNode_param_at 1 1 (nd := { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl, hs1]
            rw [evalNode_call2_clean 2 10007 0 1 (cp := org_10007) (nd := { op := 10, subop := 2, car := 0, modM := 0, imm := (10007 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]
            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 2
          rw [evalNode_proj_i128_clean 4 1 2 (nd := { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl
        rw [evalNode_call2_clean 5 10008 3 4 (cp := org_10008) (nd := { op := 10, subop := 2, car := 0, modM := 0, imm := (10008 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn3c hn4c]
        exact qstep_gen _ _ (by omega) (by omega) (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 4
      rw [evalNode_proj_i128_clean 6 0 5 (nd := { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl hn5c rfl (by dsimp only; omega)]; rfl
    have hn8 : evalNodeLive liveOrganTable org_10004 8 sl 10 = some (mkI 2) :=
      evalNode_const_i128 8 2 (nd := { op := 0, subop := 0, car := 0, modM := 0, imm := (2 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl
    have hq_lo_b : (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo ≤ 1000000001 := by
      simp only [FNTriDomainConstitutional.qTwoBodyStep]; split <;> dsimp only <;> omega
    have hq_df_b : (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff ≤ 1000000001 := by
      simp only [FNTriDomainConstitutional.qTwoBodyStep]; split <;> dsimp only <;> omega
    have hn9 : evalNodeLive liveOrganTable org_10004 9 sl 11 =
        some (mkI (2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int))) := by
      rw [evalNode_alu2_clean 9 2 0 0 8 6 (nd := { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 8, c1 := 6, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl hn8 hn6b]
      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))
    rw [evalNode_alu2_clean 10 0 0 0 9 7 (nd := { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 9, c1 := 7, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl hn9 hn7]
    have hs : 2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int) +
        ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int) =
        (((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo +
          (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo +
          (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Nat) : Int) := by omega
    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := 2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int) +
        ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int)) (by omega) (by omega))
    rw [hs] at he; exact he
  have h_eq : (((FNTriDomainConstitutional.twoBodySwapOrderQuotient.Obar (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))) : Nat) : Int)) =
      FNRefereeTriSpecs.specTwoBodyObsPipeline a b := by
    dsimp only [FNTriDomainConstitutional.twoBodySwapOrderQuotient, FNTriDomainConstitutional.qTwoBodyStep, FNTriDomainConstitutional.piSort,
                FNRefereeTriSpecs.specTwoBodyObsPipeline, FNRefereeTriSpecs.specTwoBodyQuotStep, FNRefereeTriSpecs.specTwoBodyPiSort]
    have h_toNat : ∀ k : Nat, ((k : Int)).toNat = k := fun k => by simp
    by_cases hle : a ≤ b <;> simp only [hle, ↓reduceIte, h_toNat]
    · by_cases hd : b - a = 0 <;> simp only [hd, ↓reduceIte] <;> omega
    · by_cases hd : a - b = 0 <;> simp only [hd, ↓reduceIte] <;> omega
  rw [h_eq] at h_val
  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)
end FNUntrustedCertProof
-- === UNTRUSTED_PROOF_BODY_END ===

namespace FNRefereePropositionCheck
open FNAuthorityTrusted
open FNColdLiveVerify

theorem _referee_verified_proposition (a b : Nat) (ha : a ≤ 1000000000) (hb : b ≤ 1000000000) :
    FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted.org_10004 [FNColdLiveVerify.mkI (a : Int), FNColdLiveVerify.mkI (b : Int)] 12 128 = some (FNColdLiveVerify.mkI (FNRefereeTriSpecs.specTwoBodyObsPipeline a b)) :=
  _root_.FNUntrustedCertProof._authority_sig_bind a b ha hb

end FNRefereePropositionCheck
#print axioms FNRefereePropositionCheck._referee_verified_proposition
