/-
  FN-Exp4 v1.2.1 Constitutional Formalization:
  1. Multi-Frame Shared FuelStack (every active caller/parent/grandparent frame bounded on spend)
  2. OBL-META-01: ProgObj Constructive Trace Emit & Replay Identity
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNExp4Constitutional

/-- A FuelStack stores remaining fuel for the root frame (outermost) down to the
    deepest active child frame (head of list). Spending `k` steps consumes `k`
    from EVERY active frame simultaneously so nested calls can never outspend any ancestor. -/
abbrev FuelStack := List Nat

def canSpend (k : Nat) : FuelStack → Bool
  | []      => true
  | f :: fs => decide (k ≤ f) && canSpend k fs

def spendFuel (k : Nat) : FuelStack → Option FuelStack
  | []      => some []
  | f :: fs =>
      if k ≤ f then
        match spendFuel k fs with
        | some fs' => some ((f - k) :: fs')
        | none     => none
      else
        none

def pushChildFrame (req : Nat) : FuelStack → FuelStack
  | []      => [req]
  | f :: fs => Nat.min req f :: f :: fs

theorem spendFuel_nonincreasing :
    ∀ (k : Nat) (fs fs' : FuelStack) (idx : Nat),
      spendFuel k fs = some fs' →
      match fs[idx]?, fs'[idx]? with
      | some a, some b => b + k = a
      | none, none     => True
      | _, _           => False := by
  intro k fs
  induction fs with
  | nil =>
    intro fs' idx h
    simp [spendFuel] at h
    subst h
    simp
  | cons f rest ih =>
    intro fs' idx h
    simp only [spendFuel] at h
    split at h
    · cases hrest : spendFuel k rest with
      | none => simp [hrest] at h
      | some r' =>
        simp only [hrest] at h
        injection h with hEq
        subst hEq
        cases idx with
        | zero =>
          simp only [List.getElem?_cons_zero]
          omega
        | succ j =>
          simp only [List.getElem?_cons_succ]
          exact ih r' j hrest
    · contradiction

theorem spendFuel_cons_inv (k f : Nat) (rest fs' : FuelStack)
    (h : spendFuel k (f :: rest) = some fs') :
    ∃ r', spendFuel k rest = some r' ∧ fs' = (f - k) :: r' ∧ k ≤ f := by
  simp only [spendFuel] at h
  split at h
  · rename_i hle
    cases hr : spendFuel k rest with
    | none => simp [hr] at h
    | some r' =>
      simp only [hr] at h
      injection h with heq
      exact ⟨r', rfl, heq.symm, hle⟩
  · contradiction

/-- Core nested-fuel invariant: spending `k1` then `k2` in a child/grandchild frame
    simultaneously subtracts `k1 + k2` from the parent frame AND root ancestor frame,
    making it impossible for deep child recursion to outspend any ancestor budget. -/
theorem grandChild_spend_bounds_parent_and_root (f_root f_parent req k1 k2 : Nat) :
    let fs0 : FuelStack := [f_parent, f_root]
    let fs1 := pushChildFrame req fs0
    ∀ fs2, spendFuel k1 fs1 = some fs2 →
      ∀ fs3, spendFuel k2 fs2 = some fs3 →
        k1 + k2 ≤ f_parent ∧ k1 + k2 ≤ f_root ∧ k1 + k2 ≤ req := by
  intro fs0 fs1 fs2 h1 fs3 h2
  dsimp [fs1, pushChildFrame, fs0] at h1
  rcases spendFuel_cons_inv k1 (Nat.min req f_parent) [f_parent, f_root] fs2 h1 with ⟨r1, hr1, rfl, hk1c⟩
  rcases spendFuel_cons_inv k1 f_parent [f_root] r1 hr1 with ⟨r2, hr2, rfl, hk1p⟩
  rcases spendFuel_cons_inv k1 f_root [] r2 hr2 with ⟨r3, he, rfl, hk1r⟩
  simp [spendFuel] at he; subst he
  rcases spendFuel_cons_inv k2 (Nat.min req f_parent - k1) [f_parent - k1, f_root - k1] fs3 h2 with ⟨s1, hs1, _, hk2c⟩
  rcases spendFuel_cons_inv k2 (f_parent - k1) [f_root - k1] s1 hs1 with ⟨s2, hs2, _, hk2p⟩
  rcases spendFuel_cons_inv k2 (f_root - k1) [] s2 hs2 with ⟨_, _, _, hk2r⟩
  have hm1 : Nat.min req f_parent ≤ req := Nat.min_le_left req f_parent
  have hm2 : Nat.min req f_parent ≤ f_parent := Nat.min_le_right req f_parent
  omega

/-- OBL-META-01 Formal Representation:
    A ProgObj has header metadata `(progKind, paramArgc, returnArity, dslTier, defaultCarrier, defaultModulus)`
    plus a DAG node array `nodes` and explicit `rootIdx`. We prove that emitting a constructive trace
    of `ConstructCmd`s (InitHeader + `N` PushNode commands + SetRoot) and replaying it from `emptyProg`
    reconstructs an IDENTICAL `ProgObj` whenever the input has `nodes.length > 0` and valid `rootIdx < nodes.length`. -/
structure MetaNode where
  op      : Nat
  subop   : Nat
  carrier : Nat
  slot    : Nat
  modulus : Nat
  immVal  : Int
  c0      : Nat
  c1      : Nat
  c2      : Nat
  c3      : Nat
  deriving DecidableEq, Repr

structure ProgHeader where
  progKind       : Nat
  inPortMask     : Nat
  outPortKind    : Nat
  paramArgc      : Nat
  returnArity    : Nat
  dslTier        : Nat
  defaultCarrier : Nat
  defaultModulus : Nat
  deriving DecidableEq, Repr

structure ProgObj where
  header  : ProgHeader
  nodes   : List MetaNode
  rootIdx : Nat
  deriving DecidableEq, Repr

inductive ConstructCmd where
  | initHeader (hdr : ProgHeader)
  | pushNode   (nd : MetaNode)
  | setRoot    (r : Nat)
  deriving DecidableEq, Repr

def applyCmd (p : ProgObj) : ConstructCmd → Option ProgObj
  | .initHeader hdr => some { header := hdr, nodes := [], rootIdx := 0 }
  | .pushNode nd    => some { p with nodes := p.nodes ++ [nd] }
  | .setRoot r      => if r < p.nodes.length then some { p with rootIdx := r } else none

def replayTrace : ProgObj → List ConstructCmd → Option ProgObj
  | p, []        => some p
  | p, c :: cs   => do
      let p' ← applyCmd p c
      replayTrace p' cs

def emitPushNodes : List MetaNode → List ConstructCmd
  | []        => []
  | nd :: nds => .pushNode nd :: emitPushNodes nds

def emitConstructTrace (p : ProgObj) : List ConstructCmd :=
  [.initHeader p.header] ++ emitPushNodes p.nodes ++ [.setRoot p.rootIdx]

theorem replay_pushNodes (hdr : ProgHeader) (prefixNodes remNodes : List MetaNode) :
    replayTrace { header := hdr, nodes := prefixNodes, rootIdx := 0 } (emitPushNodes remNodes) =
      some { header := hdr, nodes := prefixNodes ++ remNodes, rootIdx := 0 } := by
  induction remNodes generalizing prefixNodes with
  | nil =>
    simp [emitPushNodes, replayTrace]
  | cons nd rest ih =>
    simp only [emitPushNodes, replayTrace, applyCmd]
    dsimp only [Bind.bind, Option.bind]
    have h := ih (prefixNodes ++ [nd])
    simpa [List.append_assoc] using h

theorem replayTrace_append (p0 : ProgObj) (xs ys : List ConstructCmd) :
    replayTrace p0 (xs ++ ys) = (do let p1 ← replayTrace p0 xs; replayTrace p1 ys) := by
  induction xs generalizing p0 with
  | nil =>
    simp [replayTrace]
  | cons x xr ih =>
    simp only [List.cons_append, replayTrace]
    cases ha : applyCmd p0 x with
    | none => simp
    | some p1 => simp [ih p1]

theorem obl_meta_01_progobj_constructive_roundtrip
    (p₀ : ProgObj) (target : ProgObj) (hvalid : target.rootIdx < target.nodes.length) :
    replayTrace p₀ (emitConstructTrace target) = some target := by
  simp only [emitConstructTrace]
  rw [replayTrace_append, replayTrace_append]
  have h1 : replayTrace p₀ [.initHeader target.header] =
      some { header := target.header, nodes := [], rootIdx := 0 } := by
    simp [replayTrace, applyCmd]
  rw [h1]
  dsimp only [Bind.bind, Option.bind]
  have h2 := replay_pushNodes target.header [] target.nodes
  simp only [List.nil_append] at h2
  rw [h2]
  dsimp only [Bind.bind, Option.bind]
  simp only [replayTrace, applyCmd, hvalid, ↓reduceIte]
  rfl

#print axioms grandChild_spend_bounds_parent_and_root
#print axioms obl_meta_01_progobj_constructive_roundtrip

end FNExp4Constitutional
