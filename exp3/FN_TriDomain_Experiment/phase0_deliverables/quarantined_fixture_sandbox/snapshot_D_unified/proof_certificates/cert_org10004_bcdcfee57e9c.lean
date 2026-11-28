-- CERT_ID: cert_org10004_bcdcfee57e9c
-- ORGAN_ID: 10004
-- AST_SHA256: bcdcfee57e9ca754abd28a30fb3e8eb8e7d3ba0dc59bdcbd3b166a283756642b
-- SPEC_KIND: TwoBodyObsPipeline_R2
-- EVIDENCE_LEVEL: UniversalDomainProved
-- LEAN_THEOREM: FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes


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

namespace FNColdLiveVerify

def liveI128Min : Int := -170141183460469231731687303715884105728
def liveI128Max : Int := 170141183460469231731687303715884105727

def inI128Live (x : Int) : Bool := decide (liveI128Min ≤ x ∧ x ≤ liveI128Max)

structure LiveNode where
  op    : Nat
  subop : Nat
  car   : Nat
  modM  : Nat
  imm   : Int
  c0    : Int
  c1    : Int
  c2    : Int
  c3    : Int
  deriving DecidableEq, Repr

structure LiveProg where
  paramArgc   : Nat
  returnArity : Nat
  defaultMod  : Nat
  root        : Int
  nodes       : List LiveNode
  deriving DecidableEq, Repr

structure LiveVal where
  car  : Nat
  modM : Nat
  l0   : Int
  l1   : Int
  l2   : Int
  l3   : Int
  d0   : Int
  d1   : Int
  ar   : Nat
  deriving DecidableEq, Repr

def mkI (x : Int) : LiveVal := { car := 0, modM := 0, l0 := x, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
def mkM (x : Int) (m : Nat) : LiveVal :=
  let mi : Int := (m : Int)
  let v := if m = 0 then 0 else x % mi
  { car := 1, modM := m, l0 := v, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
def mkQ (n d : Int) : LiveVal :=
  if d = 0 then mkI 0
  else
    let n' := if d < 0 then -n else n
    let d' := if d < 0 then -d else d
    let g : Nat := Nat.gcd n'.natAbs d'.natAbs
    let gi : Int := ((if g = 0 then 1 else g) : Int)
    { car := 2, modM := 0, l0 := n'.ediv gi, l1 := 0, l2 := 0, l3 := 0, d0 := d'.ediv gi, d1 := 1, ar := 1 }

def getNode? (nodes : List LiveNode) (nid : Int) : Option LiveNode :=
  if nid < 0 then none else nodes[nid.toNat]?

def updSlot (s : Nat → LiveVal) (k : Nat) (v : LiveVal) : Nat → LiveVal :=
  fun j => if j = k then v else s j

def evalAluLive (subop car modM : Nat) (a b : LiveVal) : Option LiveVal :=
  if car = 0 then
    match subop with
    | 0 => let r := a.l0 + b.l0; if inI128Live r then some (mkI r) else none
    | 1 => let r := a.l0 - b.l0; if inI128Live r then some (mkI r) else none
    | 2 => let r := a.l0 * b.l0; if inI128Live r then some (mkI r) else none
    | 3 => if b.l0 = 0 then some (mkI 0) else some (mkI (a.l0 / b.l0))
    | 4 => if b.l0 = 0 then some (mkI 0) else some (mkI (a.l0 % b.l0))
    | 8 => some (mkI (if a.l0 < b.l0 then 1 else 0))
    | 9 => some (mkI (if a.l0 ≤ b.l0 then 1 else 0))
    | 10 => some (mkI (if a.l0 = b.l0 then 1 else 0))
    | 11 => some (mkI (if a.l0 ≠ b.l0 then 1 else 0))
    | _ => none
  else if car = 1 then
    if modM = 0 then none
    else
      let mi : Int := (modM : Int)
      let na := a.l0 % mi
      let nb := b.l0 % mi
      match subop with
      | 0 => some (mkM (na + nb) modM)
      | 1 => some (mkM (na - nb) modM)
      | 2 => some (mkM (na * nb) modM)
      | 8 => some (mkI (if na < nb then 1 else 0))
      | 9 => some (mkI (if na ≤ nb then 1 else 0))
      | 10 => some (mkI (if na = nb then 1 else 0))
      | 11 => some (mkI (if na ≠ nb then 1 else 0))
      | _ => none
  else if car = 2 then
    let an := a.l0; let ad := if a.car = 2 then a.d0 else 1
    let bn := b.l0; let bd := if b.car = 2 then b.d0 else 1
    if ad = 0 ∨ bd = 0 then none
    else match subop with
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
      if nd.op = 0 then
        if nd.car = 1 then some (mkM nd.imm effMod)
        else if nd.car = 2 then some (mkQ nd.imm 1)
        else some (mkI nd.imm)
      else if nd.op = 1 then some (slots nd.subop)
      else if nd.op = 3 then
        match evalNodeLive organs prog nd.c0 slots fuel, evalNodeLive organs prog nd.c1 slots fuel with
        | some va, some vb => evalAluLive nd.subop nd.car effMod va vb
        | _, _ => none
      else if nd.op = 4 then
        let g := fun cid => if cid < 0 then some (mkI 0) else evalNodeLive organs prog cid slots fuel
        match g nd.c0, g nd.c1, g nd.c2, g nd.c3 with
        | some v0, some v1, some v2, some v3 =>
          some { car := nd.car, modM := effMod, l0 := v0.l0, l1 := v1.l0, l2 := v2.l0, l3 := v3.l0, d0 := v0.d0, d1 := v1.d0, ar := nd.subop }
        | _, _, _, _ => none
      else if nd.op = 5 then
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
      else if nd.op = 6 then
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some bv => evalNodeLive organs prog nd.c1 (updSlot slots nd.subop bv) fuel
        | none => none
      else if nd.op = 7 then
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some cv => if cv.l0 ≠ 0 then evalNodeLive organs prog nd.c1 slots fuel else evalNodeLive organs prog nd.c2 slots fuel
        | none => none
      else if nd.op = 8 then
        match evalNodeLive organs prog nd.c0 slots fuel,
              evalNodeLive organs prog nd.c1 slots fuel,
              evalNodeLive organs prog nd.c2 slots fuel with
        | some loV, some hiV, some initAcc =>
          if hiV.l0 < loV.l0 then some initAcc
          else
            let span := (hiV.l0 - loV.l0).toNat + 1
            runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
        | _, _, _ => none
      else if nd.op = 10 then
        let oid := nd.imm.toNat
        match organs.find? (fun p => p.1 = oid) with
        | none => none
        | some (_, cp) =>
          let argSlot := fun k =>
            let cid := if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1
            if cid < 0 then mkI 0 else match evalNodeLive organs prog cid slots fuel with | some v => v | none => mkI 0
          evalNodeLive organs cp cp.root argSlot fuel
      else none

def runLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (args : List LiveVal) (fuel : Nat) : Option LiveVal :=
  let sl := fun k => match args[k]? with | some v => v | none => mkI 0
  evalNodeLive organs prog prog.root sl fuel

theorem evalNode_const_i128 {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 0) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkI v) := by
  rw [evalNodeLive, hg]; simp [ho, hc, hi]

theorem evalNode_const_modM {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) (eff : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 1)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkM v eff) := by
  rw [evalNodeLive, hg]; simp [ho, hc, heff, hi]

theorem evalNode_param_at {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (k : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 1) (hs : nd.subop = k) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (slots k) := by
  rw [evalNodeLive, hg]; simp [ho, hs]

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
  rw [evalNodeLive, hg]; simp [ho, hs, hcar, heff, hc0, hc1, h0, h1]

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
  simp [ho, hcar, heff, hs, hc0_eq, hc1_eq, hn0, hn1, hc2, hc3, h0, h1, mkI]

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
  simp [ho, hs, hc0, h0, hcar, hge]

theorem evalNode_select_true_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (ht : cv.l0 ≠ 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c1 slots fuel := by
  rw [evalNodeLive, hg]; simp [ho, hc0, hc1, h0, ht]

theorem evalNode_select_false_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c2 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc2 : nd.c2 = c2)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (hf : cv.l0 = 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c2 slots fuel := by
  rw [evalNodeLive, hg]; simp [ho, hc0, hc2, h0, hf]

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
  rw [evalNodeLive, hg]; simp [ho]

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
  simp [ho, himm, hc0_eq, hc1_eq, hf]
  congr 1
  funext k
  rcases k with _ | _ | _ | _ | k
  · simp [hn0, h0]
  · simp [hn1, h1]
  · simp [hc2]
  · simp [hc3]
  · simp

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
  simp [evalAluLive, mkM, hm]

theorem evalAlu_mod_sub {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 1 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) - (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, hm]

theorem evalAlu_mod_mul {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 2 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) * (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, hm]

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

namespace FNAuthorityCert
open FNColdLiveVerify

def _authority_ast_sha256 : String := "bcdcfee57e9ca754abd28a30fb3e8eb8e7d3ba0dc59bdcbd3b166a283756642b"
example := @FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes

def org_10000 : LiveProg := {
  paramArgc := 2,
  returnArity := 2,
  defaultMod := 1000000007,
  root := 8,
  nodes := [{ op := 1, subop := 0, car := 1, modM := 1000000007, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 1, modM := 1000000007, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 1, modM := 1000000007, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 1, modM := 1000000007, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 1, modM := 1000000007, imm := (3 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 6, c1 := 4, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 1, modM := 1000000007, imm := (0 : Int), c0 := 5, c1 := 7, c2 := -1, c3 := -1 }]
}

def org_10001 : LiveProg := {
  paramArgc := 2,
  returnArity := 2,
  defaultMod := 0,
  root := 8,
  nodes := [{ op := 1, subop := 0, car := 2, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 2, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 2, modM := 0, imm := (5 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 2, modM := 0, imm := (5 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 2, modM := 0, imm := (7 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 2, modM := 0, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 2, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 2, modM := 0, imm := (0 : Int), c0 := 6, c1 := 4, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 2, modM := 0, imm := (0 : Int), c0 := 5, c1 := 7, c2 := -1, c3 := -1 }]
}

def org_10005 : LiveProg := {
  paramArgc := 4,
  returnArity := 2,
  defaultMod := 998244353,
  root := 7,
  nodes := [{ op := 1, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 3, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := 5, c1 := 1, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 4, c1 := 6, c2 := -1, c3 := -1 }]
}

def org_10003 : LiveProg := {
  paramArgc := 2,
  returnArity := 2,
  defaultMod := 998244353,
  root := 8,
  nodes := [{ op := 1, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 1, modM := 998244353, imm := (13 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 1, modM := 998244353, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 1, modM := 998244353, imm := (13 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 1, modM := 998244353, imm := (11 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 1, modM := 998244353, imm := (0 : Int), c0 := 5, c1 := 6, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 1, modM := 998244353, imm := (0 : Int), c0 := 2, c1 := 7, c2 := -1, c3 := -1 }]
}

def org_10006 : LiveProg := {
  paramArgc := 2,
  returnArity := 2,
  defaultMod := 0,
  root := 13,
  nodes := [{ op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 0, modM := 0, imm := (2 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 2, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 2, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 }, { op := 3, subop := 10, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }, { op := 3, subop := 8, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 6, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 1, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 5, c2 := -1, c3 := -1 }, { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 8, c1 := 10, c2 := 11, c3 := -1 }, { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 7, c1 := 9, c2 := 12, c3 := -1 }]
}

def org_10007 : LiveProg := {
  paramArgc := 2,
  returnArity := 2,
  defaultMod := 0,
  root := 7,
  nodes := [{ op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 9, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }, { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 0, c2 := -1, c3 := -1 }, { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 4, c2 := -1, c3 := -1 }, { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 5, c2 := 6, c3 := -1 }]
}

def org_10008 : LiveProg := {
  paramArgc := 2,
  returnArity := 2,
  defaultMod := 0,
  root := 9,
  nodes := [{ op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 0, modM := 0, imm := (1 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 10, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 2, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 }, { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 3, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := 3, c2 := -1, c3 := -1 }, { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := 6, c2 := -1, c3 := -1 }, { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 4, c1 := 7, c2 := 8, c3 := -1 }]
}

def org_10004 : LiveProg := {
  paramArgc := 2,
  returnArity := 1,
  defaultMod := 0,
  root := 10,
  nodes := [{ op := 1, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 1, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 10, subop := 2, car := 0, modM := 0, imm := (10007 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }, { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 }, { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := -1, c2 := -1, c3 := -1 }, { op := 10, subop := 2, car := 0, modM := 0, imm := (10008 : Int), c0 := 3, c1 := 4, c2 := -1, c3 := -1 }, { op := 5, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := -1, c2 := -1, c3 := -1 }, { op := 5, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 5, c1 := -1, c2 := -1, c3 := -1 }, { op := 0, subop := 0, car := 0, modM := 0, imm := (2 : Int), c0 := -1, c1 := -1, c2 := -1, c3 := -1 }, { op := 3, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 8, c1 := 6, c2 := -1, c3 := -1 }, { op := 3, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 9, c1 := 7, c2 := -1, c3 := -1 }]
}

def liveOrganTable : List (Nat × LiveProg) := [(10000, org_10000), (10001, org_10001), (10005, org_10005), (10003, org_10003), (10006, org_10006), (10007, org_10007), (10008, org_10008), (10004, org_10004)]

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
    have h3 : evalNodeLive organs org_10007 3 slots (f + 2) = some (mkI ((b - a : Nat) : Int)) := by
      rw [evalNode_alu2_clean 3 1 0 0 1 0 (nd := { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 0, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h1b h0b]
      have hs : (b : Int) - (a : Int) = ((b - a : Nat) : Int) := by omega
      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (b : Int) - (a : Int)) (by omega) (by omega))
      rw [hs] at he; exact he
    exact evalNode_tuple2_clean 5 0 0 2 0 3 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 3, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h0a h3
  · have h1i : ¬ ((a : Int) ≤ (b : Int)) := by omega
    have hf : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, h1i]
    rw [evalNode_select_false_clean 7 2 6 (nd := { op := 7, subop := 0, car := 0, modM := 0, imm := (0 : Int), c0 := 2, c1 := 5, c2 := 6, c3 := -1 }) (by decide) rfl rfl rfl h2 hf]
    simp only [h1, ↓reduceIte]
    have h4 : evalNodeLive organs org_10007 4 slots (f + 2) = some (mkI ((a - b : Nat) : Int)) := by
      rw [evalNode_alu2_clean 4 1 0 0 0 1 (nd := { op := 3, subop := 1, car := 0, modM := 0, imm := (0 : Int), c0 := 0, c1 := 1, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl h0b h1b]
      have hs : (a : Int) - (b : Int) = ((a - b : Nat) : Int) := by omega
      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (a : Int) - (b : Int)) (by omega) (by omega))
      rw [hs] at he; exact he
    exact evalNode_tuple2_clean 6 0 0 2 1 4 (nd := { op := 4, subop := 2, car := 0, modM := 0, imm := (0 : Int), c0 := 1, c1 := 4, c2 := -1, c3 := -1 }) (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h1a h4

theorem qstep_gen {organs : List (Nat × LiveProg)} (lo df : Nat) (hlo : lo ≤ 1000000000) (hdf : df ≤ 1000000000)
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
    runLive liveOrganTable org_10004 [mkI (a : Int), mkI (b : Int)] 12 =
      some (mkI (((FNTriDomainConstitutional.twoBodyStep (a, b)).1 + (FNTriDomainConstitutional.twoBodyStep (a, b)).2 : Nat) : Int)) := by
  have hc := FNTriDomainConstitutional.twoBodySwapOrderQuotient_commutes (a, b)
  rw [hc.2]
  dsimp only [FNTriDomainConstitutional.twoBodySwapOrderQuotient]
  let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0
  have hs0 : sl 0 = mkI (a : Int) := rfl
  have hs1 : sl 1 = mkI (b : Int) := rfl
  rw [runLive_2 (r := 10) (f := 0) (k := 12) rfl rfl]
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
      exact qstep_gen _ _ hpi_lo_b hpi_df_b (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 5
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
      exact qstep_gen _ _ hpi_lo_b hpi_df_b (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 4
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

end FNAuthorityCert
#print axioms FNAuthorityCert._authority_sig_bind
