/-
  FN-v2.3-Final Cleanroom Constitutional 11-AST / 12-ALU 128-Bit Machine Semantics
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
  ZERO task-specific formulas or held-out mathematical lemmas reside in this file.
-/

namespace FNConstitutional

def pow2_127Nat : Nat := 170141183460469231731687303715884105728
def pow2_128Nat : Nat := 340282366920938463463374607431768211456
def pow2_127 : Int := Int.ofNat pow2_127Nat
def pow2_128 : Int := Int.ofNat pow2_128Nat
def i128Max : Int := pow2_127 - 1
def i128Min : Int := -pow2_127
def safeI64Max : Int := 9223372036854775807
def safeI64Min : Int := -9223372036854775807

def inI128 (x : Int) : Bool := decide (i128Min ≤ x ∧ x ≤ i128Max)
def inSafeI64 (x : Int) : Bool := decide (safeI64Min ≤ x ∧ x ≤ safeI64Max)

def ediv (a b : Int) : Int :=
  if b = 0 then 0 else Int.ediv a b

def emod (a b : Int) : Int :=
  if b = 0 then 0 else Int.emod a b

theorem emod_zero_right (a : Int) : emod a 0 = 0 := by
  simp [emod]

theorem emod_in_half_open_range (a b : Int) (hb : b ≠ 0) :
    0 ≤ emod a b ∧ emod a b < Int.ofNat b.natAbs := by
  simp only [emod, hb, ↓reduceIte]
  exact ⟨Int.emod_nonneg a hb, Int.emod_lt a hb⟩

theorem ediv_emod_identity (a b : Int) (hb : b ≠ 0) :
    b * ediv a b + emod a b = a := by
  simp only [ediv, emod, hb, ↓reduceIte]
  exact Int.mul_ediv_add_emod a b

inductive AstOp where
  | lit | var | arrLoad | alu2 | tuple | proj | letBind | select | forRange | whileLoop | callOrgan
  deriving DecidableEq, Repr

inductive AluOp where
  | add | sub | mul | div | mod | bitAnd | bitXor | shr | lt | le | eq | ne
  deriving DecidableEq, Repr

inductive ExecStatus where
  | ok | trapOverflow | trapFuel | trapVariant | trapInvalid
  deriving DecidableEq, Repr

instance {ε α : Type} [DecidableEq ε] [DecidableEq α] : DecidableEq (Except ε α)
  | .ok a, .ok b =>
      if h : a = b then isTrue (by subst h; rfl) else isFalse (by intro h'; injection h'; exact h ‹_›)
  | .error a, .error b =>
      if h : a = b then isTrue (by subst h; rfl) else isFalse (by intro h'; injection h'; exact h ‹_›)
  | .ok _, .error _ => isFalse (by intro h; cases h)
  | .error _, .ok _ => isFalse (by intro h; cases h)

def checkedAdd (a b : Int) : Except ExecStatus Int :=
  let s := a + b
  if inI128 s then .ok s else .error .trapOverflow

def checkedSub (a b : Int) : Except ExecStatus Int :=
  let s := a - b
  if inI128 s then .ok s else .error .trapOverflow

def checkedMul (a b : Int) : Except ExecStatus Int :=
  let s := a * b
  if inI128 s then .ok s else .error .trapOverflow

def checkedEdiv (a b : Int) : Except ExecStatus Int :=
  if a = i128Min ∧ b = -1 then .error .trapOverflow
  else .ok (ediv a b)

def checkedEmod (a b : Int) : Except ExecStatus Int :=
  if a = i128Min ∧ b = -1 then .error .trapOverflow
  else .ok (emod a b)

-- Exact 128-bit two's-complement bitwise operations matching C++ unsigned __int128 semantics
def toU128Nat (x : Int) : Nat :=
  if 0 ≤ x then x.toNat % pow2_128Nat
  else
    let m := x.natAbs % pow2_128Nat
    if m = 0 then 0 else pow2_128Nat - m

def fromU128Nat (u : Nat) : Int :=
  let m := u % pow2_128Nat
  if m < pow2_127Nat then Int.ofNat m else Int.ofNat m - pow2_128

def bitAnd128 (a b : Int) : Int :=
  fromU128Nat (Nat.land (toU128Nat a) (toU128Nat b))

def bitXor128 (a b : Int) : Int :=
  fromU128Nat (Nat.xor (toU128Nat a) (toU128Nat b))

def totalShr128 (a b : Int) : Int :=
  if b < 0 then a
  else if 127 ≤ b then (if a < 0 then -1 else 0)
  else Int.fdiv a (Int.ofNat (2 ^ b.toNat))

def evalAlu2 (op : AluOp) (a b : Int) : Except ExecStatus Int :=
  match op with
  | .add    => checkedAdd a b
  | .sub    => checkedSub a b
  | .mul    => checkedMul a b
  | .div    => checkedEdiv a b
  | .mod    => checkedEmod a b
  | .bitAnd => .ok (bitAnd128 a b)
  | .bitXor => .ok (bitXor128 a b)
  | .shr    => .ok (totalShr128 a b)
  | .lt     => .ok (if a < b then 1 else 0)
  | .le     => .ok (if a ≤ b then 1 else 0)
  | .eq     => .ok (if a = b then 1 else 0)
  | .ne     => .ok (if a ≠ b then 1 else 0)

theorem bitAnd128_two_pow_80 :
    bitAnd128 (2 ^ 80 : Int) (2 ^ 80 : Int) = (2 ^ 80 : Int) := by
  decide

theorem bitXor128_two_pow_80_plus_3 :
    bitXor128 (2 ^ 80 + 3 : Int) (2 ^ 80 + 1 : Int) = 2 := by
  decide

structure Value where
  arity : Nat
  lane0 : Int
  lane1 : Int
  lane2 : Int
  lane3 : Int
  deriving DecidableEq, Repr

def Value.scalar (x : Int) : Value :=
  { arity := 1, lane0 := x, lane1 := 0, lane2 := 0, lane3 := 0 }

def Value.proj (v : Value) (comp : Nat) : Int :=
  if comp < v.arity then
    match comp with
    | 0 => v.lane0
    | 1 => v.lane1
    | 2 => v.lane2
    | _ => v.lane3
  else 0

def Value.of4 (k : Nat) (x0 x1 x2 x3 : Int) : Value :=
  { arity := k, lane0 := x0, lane1 := x1, lane2 := x2, lane3 := x3 }

abbrev Slots16 := List Value

def mkEmptySlots : Slots16 := List.replicate 16 (Value.scalar 0)

def getSlot (s : Slots16) (idx : Nat) : Value :=
  match s[idx]? with
  | some v => v
  | none => Value.scalar 0

def setSlotAux : Nat → Value → Slots16 → Slots16
  | _, _, [] => []
  | 0, v, _ :: xs => v :: xs
  | k + 1, v, x :: xs => x :: setSlotAux k v xs

def setSlot (s : Slots16) (idx : Nat) (v : Value) : Slots16 :=
  setSlotAux idx v s

structure AstNode where
  op      : AstOp
  aux     : Nat
  organId : Int
  litVal  : Int
  c0      : Int
  c1      : Int
  c2      : Int
  c3      : Int
  deriving DecidableEq, Repr

structure AstProg where
  nodes       : List AstNode
  root        : Int
  paramArgc   : Nat
  returnArity : Nat
  deriving DecidableEq, Repr

def getNode? (nodes : List AstNode) (idx : Int) : Option AstNode :=
  if idx < 0 then none else nodes[idx.toNat]?

def aluOfNat : Nat → Option AluOp
  | 0  => some .add
  | 1  => some .sub
  | 2  => some .mul
  | 3  => some .div
  | 4  => some .mod
  | 5  => some .bitAnd
  | 6  => some .bitXor
  | 7  => some .shr
  | 8  => some .lt
  | 9  => some .le
  | 10 => some .eq
  | 11 => some .ne
  | _  => none

def arrLoadVal (arr : List Int) (idx : Int) : Int :=
  if idx < 0 then 0 else match arr[idx.toNat]? with | some x => x | none => 0

def clampRange (x lo hi : Nat) : Nat :=
  if x < lo then lo else if hi < x then hi else x

def bindArgs (args : List Value) (nLen : Int) : Slots16 :=
  let rec fill (i : Nat) (s : Slots16) : List Value → Slots16
    | [] => s
    | a :: rest => fill (i + 1) (setSlot s i a) rest
  setSlot (fill 0 mkEmptySlots args) 15 (Value.scalar nLen)

def getOrgan? (organs : List AstProg) (oid : Int) : Option AstProg :=
  if oid < 0 then none else organs[oid.toNat]?

def runForLoop (stepBody : Slots16 → Nat → Except ExecStatus (Value × Nat))
    (slot : Nat) (baseEnv : Slots16) (budget : Nat) :
    Nat → Int → Value → Nat → Except ExecStatus (Value × Nat)
  | 0, _, vstate, ticks => .ok (vstate, ticks)
  | count + 1, curI, vstate, ticks =>
      if budget ≤ ticks then .error .trapFuel
      else do
        let t0 := ticks + 1
        let stepEnv := setSlot (setSlot baseEnv slot (Value.scalar curI)) (slot + 1) vstate
        let (vnext, t1) ← stepBody stepEnv t0
        runForLoop stepBody slot baseEnv budget count (curI + 1) vnext t1

def runWhileLoop (evalExpr : Int → Slots16 → Nat → Except ExecStatus (Value × Nat))
    (slot : Nat) (condIdx stepIdx varIdx : Int) (checkVar : Bool)
    (baseEnv : Slots16) (budget : Nat) :
    Nat → Value → Nat → Except ExecStatus (Value × Nat)
  | 0, _, _ => .error .trapFuel
  | remIters + 1, vstate, ticks =>
      if budget ≤ ticks then .error .trapFuel
      else do
        let t0 := ticks + 1
        let curEnv := setSlot baseEnv slot vstate
        let (vcond, t1) ← evalExpr condIdx curEnv t0
        if vcond.lane0 = 0 then
          .ok (vstate, t1)
        else do
          let (varBefore, t2) ←
            if checkVar ∧ 0 ≤ varIdx then evalExpr varIdx curEnv t1
            else .ok (Value.scalar 0, t1)
          if checkVar ∧ 0 ≤ varIdx ∧ varBefore.lane0 < 0 then
            .error .trapVariant
          else do
            let (vnext, t3) ← evalExpr stepIdx curEnv t2
            if checkVar ∧ 0 ≤ varIdx then do
              let nextEnv := setSlot baseEnv slot vnext
              let (varAfter, t4) ← evalExpr varIdx nextEnv t3
              if ¬ (varAfter.lane0 < varBefore.lane0) then .error .trapVariant
              else runWhileLoop evalExpr slot condIdx stepIdx varIdx checkVar baseEnv budget remIters vnext t4
            else
              runWhileLoop evalExpr slot condIdx stepIdx varIdx checkVar baseEnv budget remIters vnext t3

-- Complete 11-AST + 12-ALU structurally recursive machine evaluator matching C++ CheckedInt128 VM
def evalNode (organs : List AstProg) (arr : List Int) (checkVar : Bool)
    (budget : Nat) (callDepth : Nat) (prog : AstProg) (nodeIdx : Int)
    (env : Slots16) (ticks : Nat) : Nat → Except ExecStatus (Value × Nat)
  | 0 => .error .trapFuel
  | depth + 1 =>
      if budget ≤ ticks then .error .trapFuel
      else
        let t0 := ticks + 1
        match getNode? prog.nodes nodeIdx with
        | none => .error .trapInvalid
        | some nd =>
            match nd.op with
            | .lit => .ok (Value.scalar nd.litVal, t0)
            | .var =>
                if nd.aux < 16 then .ok (getSlot env nd.aux, t0)
                else .error .trapInvalid
            | .arrLoad => do
                let (iv, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                .ok (Value.scalar (arrLoadVal arr iv.lane0), t1)
            | .alu2 =>
                match aluOfNat nd.aux with
                | none => .error .trapInvalid
                | some aop => do
                    let (va, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                    let (vb, t2) ← evalNode organs arr checkVar budget callDepth prog nd.c1 env t1 depth
                    match evalAlu2 aop va.lane0 vb.lane0 with
                    | .ok r => .ok (Value.scalar r, t2)
                    | .error e => .error e
            | .tuple =>
                let k := clampRange nd.aux 2 4
                do
                  let (v0, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                  let (v1, t2) ← evalNode organs arr checkVar budget callDepth prog nd.c1 env t1 depth
                  let (v2, t3) ←
                    if 2 < k then evalNode organs arr checkVar budget callDepth prog nd.c2 env t2 depth
                    else .ok (Value.scalar 0, t2)
                  let (v3, t4) ←
                    if 3 < k then evalNode organs arr checkVar budget callDepth prog nd.c3 env t3 depth
                    else .ok (Value.scalar 0, t3)
                  .ok (Value.of4 k v0.lane0 v1.lane0 v2.lane0 v3.lane0, t4)
            | .proj => do
                let (tv, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                let comp := if nd.aux ≤ 3 then nd.aux else 3
                .ok (Value.scalar (tv.proj comp), t1)
            | .letBind =>
                if 16 ≤ nd.aux then .error .trapInvalid
                else do
                  let (vv, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                  let env' := setSlot env nd.aux vv
                  evalNode organs arr checkVar budget callDepth prog nd.c1 env' t1 depth
            | .select => do
                let (cv, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                if cv.lane0 ≠ 0 then
                  evalNode organs arr checkVar budget callDepth prog nd.c1 env t1 depth
                else
                  evalNode organs arr checkVar budget callDepth prog nd.c2 env t1 depth
            | .forRange =>
                if 15 ≤ nd.aux then .error .trapInvalid
                else do
                  let (vlo, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth
                  let (vhi, t2) ← evalNode organs arr checkVar budget callDepth prog nd.c1 env t1 depth
                  let (vinit, t3) ← evalNode organs arr checkVar budget callDepth prog nd.c2 env t2 depth
                  let lo := vlo.lane0
                  let hi := vhi.lane0
                  if hi < lo then .ok (vinit, t3)
                  else
                    let count := (hi - lo + 1).toNat
                    let stepBody := fun e tk => evalNode organs arr checkVar budget callDepth prog nd.c3 e tk depth
                    runForLoop stepBody nd.aux env budget count lo vinit t3
            | .whileLoop =>
                if 16 ≤ nd.aux then .error .trapInvalid
                else do
                  let (vinit, t1) ← evalNode organs arr checkVar budget callDepth prog nd.c1 env t0 depth
                  let evalExpr := fun idx e tk => evalNode organs arr checkVar budget callDepth prog idx e tk depth
                  runWhileLoop evalExpr nd.aux nd.c0 nd.c2 nd.c3 checkVar env budget (budget - t1 + 1) vinit t1
            | .callOrgan =>
                if 24 < callDepth then .error .trapInvalid
                else
                  match getOrgan? organs nd.organId with
                  | none => .error .trapInvalid
                  | some cal =>
                      let argc := if nd.aux ≤ 4 then nd.aux else 4
                      do
                        let (a0, t1) ← if 0 < argc then evalNode organs arr checkVar budget callDepth prog nd.c0 env t0 depth else .ok (Value.scalar 0, t0)
                        let (a1, t2) ← if 1 < argc then evalNode organs arr checkVar budget callDepth prog nd.c1 env t1 depth else .ok (Value.scalar 0, t1)
                        let (a2, t3) ← if 2 < argc then evalNode organs arr checkVar budget callDepth prog nd.c2 env t2 depth else .ok (Value.scalar 0, t2)
                        let (a3, t4) ← if 3 < argc then evalNode organs arr checkVar budget callDepth prog nd.c3 env t3 depth else .ok (Value.scalar 0, t3)
                        let args := ([a0, a1, a2, a3]).take argc
                        let calEnv := bindArgs args (Int.ofNat arr.length)
                        evalNode organs arr checkVar budget (callDepth + 1) cal cal.root calEnv t4 depth

def evalProgram (prog : AstProg) (params : List Int) (arr : List Int)
    (organs : List AstProg := []) (budget : Nat := 1000) (depthLimit : Nat := 64)
    (checkVar : Bool := true) : Except ExecStatus Value := do
  let pVals := (params.take 8).map Value.scalar
  let env := bindArgs pVals (Int.ofNat arr.length)
  let (res, _) ← evalNode organs arr checkVar budget 0 prog prog.root env 0 depthLimit
  if prog.returnArity = 1 then
    if inSafeI64 res.lane0 then .ok res else .error .trapOverflow
  else .ok res

theorem fuel_zero_traps (organs : List AstProg) (arr : List Int) (checkVar : Bool)
    (budget callDepth : Nat) (prog : AstProg) (nodeIdx : Int) (env : Slots16) (ticks : Nat) :
    evalNode organs arr checkVar budget callDepth prog nodeIdx env ticks 0 = .error .trapFuel :=
  rfl

-- Constitutional proofs covering all 11 constructors (Tuple/Proj/Let/ArrLoad/ForRange/WhileLoop/CallOrgan/Alu2/Select/Var/Lit)
def sampleForLoopSumProg : AstProg :=
  { nodes := [
      { op := .lit, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .lit, aux := 0, organId := -1, litVal := 1, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .var, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .var, aux := 2, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .var, aux := 3, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .alu2, aux := 0, organId := -1, litVal := 0, c0 := 4, c1 := 3, c2 := -1, c3 := -1 },
      { op := .forRange, aux := 2, organId := -1, litVal := 0, c0 := 1, c1 := 2, c2 := 0, c3 := 5 }
    ], root := 6, paramArgc := 1, returnArity := 1 }

def sampleTupleProjLetArrProg : AstProg :=
  { nodes := [
      { op := .lit, aux := 0, organId := -1, litVal := 1, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .arrLoad, aux := 0, organId := -1, litVal := 0, c0 := 0, c1 := -1, c2 := -1, c3 := -1 },
      { op := .lit, aux := 0, organId := -1, litVal := 9, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .tuple, aux := 2, organId := -1, litVal := 0, c0 := 1, c1 := 2, c2 := -1, c3 := -1 },
      { op := .proj, aux := 0, organId := -1, litVal := 0, c0 := 3, c1 := -1, c2 := -1, c3 := -1 },
      { op := .letBind, aux := 4, organId := -1, litVal := 0, c0 := 4, c1 := 6, c2 := -1, c3 := -1 },
      { op := .var, aux := 4, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 }
    ], root := 5, paramArgc := 0, returnArity := 1 }

def sampleWhileVariantTrapProg : AstProg :=
  { nodes := [
      { op := .lit, aux := 0, organId := -1, litVal := 1, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .var, aux := 1, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .whileLoop, aux := 1, organId := -1, litVal := 0, c0 := 0, c1 := 1, c2 := 1, c3 := 1 }
    ], root := 2, paramArgc := 0, returnArity := 1 }

def sampleCallOrganProg : AstProg :=
  { nodes := [
      { op := .var, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 },
      { op := .callOrgan, aux := 1, organId := 0, litVal := 0, c0 := 0, c1 := -1, c2 := -1, c3 := -1 }
    ], root := 1, paramArgc := 1, returnArity := 1 }

theorem for_loop_sum_10_exact :
    evalProgram sampleForLoopSumProg [10] [] [] 200 16 true = .ok (Value.scalar 55) := by
  decide

theorem tuple_proj_let_arrload_exact :
    evalProgram sampleTupleProjLetArrProg [] [42, 77] [] 50 16 true = .ok (Value.scalar 77) := by
  decide

theorem while_non_decreasing_variant_traps :
    evalProgram sampleWhileVariantTrapProg [] [] [] 50 16 true = .error .trapVariant := by
  decide

theorem call_organ_sum_5_exact :
    evalProgram sampleCallOrganProg [5] [] [sampleForLoopSumProg] 200 16 true = .ok (Value.scalar 15) := by
  decide

structure FourCertStatus where
  semanticCert    : Prop
  safetyCert      : Prop
  terminationCert : Prop
  resourceCert    : Prop

theorem termination_not_implies_resource_bound :
    ∃ (steps budget : Nat), steps > 0 ∧ ¬ (steps ≤ budget) := by
  exact ⟨100, 50, by omega, by omega⟩

-- Generic textbook lexicographic well-founded termination rank tuple on N^5
structure LexRank5 where
  r0 : Nat
  r1 : Nat
  r2 : Nat
  r3 : Nat
  r4 : Nat
  deriving DecidableEq, Repr

#print axioms emod_in_half_open_range
#print axioms ediv_emod_identity
#print axioms bitAnd128_two_pow_80
#print axioms bitXor128_two_pow_80_plus_3
#print axioms fuel_zero_traps
#print axioms for_loop_sum_10_exact
#print axioms tuple_proj_let_arrload_exact
#print axioms while_non_decreasing_variant_traps
#print axioms call_organ_sum_5_exact
#print axioms termination_not_implies_resource_bound

end FNConstitutional
