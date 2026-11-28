/-
  FN-PhysX v2.1 Prefix-Free Bitstream Codec (DSL-Core 11 + DSL-Memory 3 + 4 CarrierTags)
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNPhysKraftCodec

abbrev Bits := List Bool

def encodeUint : Nat → Nat → Bits
  | 0, _     => []
  | w + 1, v => encodeUint w (v / 2) ++ [decide (v % 2 = 1)]

def decodeUint : Nat → Bits → Option (Nat × Bits)
  | 0, bs     => some (0, bs)
  | w + 1, bs => do
      let (hi, rem1) ← decodeUint w bs
      match rem1 with
      | []        => none
      | b :: rem2 => some (hi * 2 + (if b then 1 else 0), rem2)

theorem decodeUint_encodeUint_append (w v : Nat) (hv : v < 2 ^ w) (rest : Bits) :
    decodeUint w (encodeUint w v ++ rest) = some (v, rest) := by
  induction w generalizing v rest with
  | zero =>
    have hv0 : v = 0 := by have : 2 ^ 0 = 1 := rfl; omega
    subst hv0
    simp [encodeUint, decodeUint]
  | succ k ih =>
    simp only [encodeUint, List.append_assoc, List.cons_append, List.nil_append]
    have hpow : 2 ^ (k + 1) = 2 * 2 ^ k := by rw [Nat.pow_succ, Nat.mul_comm]
    have hdiv : v / 2 < 2 ^ k := by omega
    rw [decodeUint, ih (v / 2) hdiv]
    simp only [Bind.bind, Option.bind]
    have hmod : (if decide (v % 2 = 1) then 1 else 0) = v % 2 := by
      cases Nat.mod_two_eq_zero_or_one v with
      | inl h => simp [h]
      | inr h => simp [h]
    rw [hmod]
    have hrec : v / 2 * 2 + v % 2 = v := by omega
    simp [hrec]

def bitLenPos (n : Nat) : Nat :=
  if n ≤ 1 then 0 else 1 + bitLenPos (n / 2)
termination_by n
decreasing_by omega

theorem bitLenPos_one : bitLenPos 1 = 0 := by simp [bitLenPos]

theorem bitLenPos_succ (n : Nat) (hn : 2 ≤ n) :
    bitLenPos n = 1 + bitLenPos (n / 2) := by
  rw [bitLenPos]
  have hnot : ¬ (n ≤ 1) := by omega
  simp [hnot]

theorem two_pow_bitLenPos_bounds : ∀ (n : Nat), 1 ≤ n →
    2 ^ bitLenPos n ≤ n ∧ n < 2 ^ (bitLenPos n + 1) := by
  intro n hn
  induction n using Nat.strongRecOn with
  | ind n ih =>
    by_cases h1 : n = 1
    · subst h1; simp [bitLenPos_one]
    · have hn2 : 2 ≤ n := by omega
      have hdiv1 : 1 ≤ n / 2 := by omega
      have hdivlt : n / 2 < n := by omega
      have ⟨hl, hr⟩ := ih (n / 2) hdivlt hdiv1
      rw [bitLenPos_succ n hn2]
      have hpa : 2 ^ (1 + bitLenPos (n / 2)) = 2 * 2 ^ bitLenPos (n / 2) := by rw [Nat.pow_add, Nat.pow_one]
      have hpb : 2 ^ (1 + bitLenPos (n / 2) + 1) = 2 * 2 ^ (bitLenPos (n / 2) + 1) := by
        have : 1 + bitLenPos (n / 2) + 1 = 1 + (bitLenPos (n / 2) + 1) := by omega
        rw [this, Nat.pow_add, Nat.pow_one]
      rw [hpa, hpb]; omega

def replicateFalse : Nat → Bits
  | 0     => []
  | k + 1 => false :: replicateFalse k

def encodeGamma (n : Nat) : Bits :=
  let k := bitLenPos n
  replicateFalse k ++ [true] ++ encodeUint k (n - 2 ^ k)

def decodeGammaCountZeros : Nat → Bits → Option (Nat × Bits)
  | _, []           => none
  | acc, false :: r => decodeGammaCountZeros (acc + 1) r
  | acc, true :: r  => do
      let (lo, rest) ← decodeUint acc r
      some (2 ^ acc + lo, rest)

theorem decodeGammaCountZeros_append (k acc v : Nat) (hv : v < 2 ^ (k + acc)) (rest : Bits) :
    decodeGammaCountZeros acc (replicateFalse k ++ [true] ++ encodeUint (k + acc) v ++ rest) =
      some (2 ^ (k + acc) + v, rest) := by
  induction k generalizing acc v with
  | zero =>
    simp only [replicateFalse, List.nil_append, List.cons_append, Nat.zero_add] at hv ⊢
    rw [decodeGammaCountZeros, decodeUint_encodeUint_append acc v hv rest]; rfl
  | succ m ih =>
    simp only [replicateFalse, List.cons_append, List.append_assoc]
    rw [decodeGammaCountZeros]
    have heq : m + (acc + 1) = m + 1 + acc := by omega
    have hstep := ih (acc + 1) v (by rw [heq]; exact hv)
    simpa only [heq, List.append_assoc, List.cons_append, List.nil_append] using hstep

theorem decodeGamma_encodeGamma_append (n : Nat) (hn : 1 ≤ n) (rest : Bits) :
    decodeGammaCountZeros 0 (encodeGamma n ++ rest) = some (n, rest) := by
  have ⟨hl, hr⟩ := two_pow_bitLenPos_bounds n hn
  have hpow : 2 ^ (bitLenPos n + 1) = 2 * 2 ^ bitLenPos n := by rw [Nat.pow_succ, Nat.mul_comm]
  have hv : n - 2 ^ bitLenPos n < 2 ^ (bitLenPos n + 0) := by simp only [Nat.add_zero]; omega
  have hres := decodeGammaCountZeros_append (bitLenPos n) 0 (n - 2 ^ bitLenPos n) hv rest
  simp only [Nat.add_zero] at hres
  have hsum : 2 ^ bitLenPos n + (n - 2 ^ bitLenPos n) = n := by omega
  rw [hsum] at hres
  simpa [encodeGamma, List.append_assoc] using hres

def encodeNat0 (n : Nat) : Bits := encodeGamma (n + 1)
def decodeNat0 (bs : Bits) : Option (Nat × Bits) :=
  match decodeGammaCountZeros 0 bs with
  | none          => none
  | some (m, rst) => if m = 0 then none else some (m - 1, rst)

theorem decodeNat0_encodeNat0_append (n : Nat) (rest : Bits) :
    decodeNat0 (encodeNat0 n ++ rest) = some (n, rest) := by
  have hn : 1 ≤ n + 1 := by omega
  simp only [encodeNat0, decodeNat0]
  rw [decodeGamma_encodeGamma_append (n + 1) hn rest]
  simp

structure PhysNodeCode where
  op      : Nat -- 0..13 (11 DSL-Core + 3 DSL-Memory)
  subOp   : Nat -- 0..15 (ALU / Tuple arity / Proj idx)
  carrier : Nat -- 0..3  (Int128 / ModM / ExactRat / IntervalQ64)
  dslTier : Nat -- 0..1  (Core11 / Memory14)
  varIdx  : Nat
  litMag  : Nat
  c0      : Nat
  c1      : Nat
  c2      : Nat
  c3      : Nat
  deriving DecidableEq, Repr

def ValidPhysNode (n : PhysNodeCode) : Prop :=
  n.op < 16 ∧ n.subOp < 16 ∧ n.carrier < 4 ∧ n.dslTier < 2

def encodePhysNode (n : PhysNodeCode) : Bits :=
  encodeUint 4 n.op ++ encodeUint 4 n.subOp ++ encodeUint 2 n.carrier ++ encodeUint 1 n.dslTier ++
  encodeNat0 n.varIdx ++ encodeNat0 n.litMag ++
  encodeNat0 n.c0 ++ encodeNat0 n.c1 ++ encodeNat0 n.c2 ++ encodeNat0 n.c3

def decodePhysNode (bs : Bits) : Option (PhysNodeCode × Bits) := do
  let (opv, r1) ← decodeUint 4 bs
  let (sop, r2) ← decodeUint 4 r1
  let (car, r3) ← decodeUint 2 r2
  let (dtr, r4) ← decodeUint 1 r3
  let (vix, r5) ← decodeNat0 r4
  let (lmg, r6) ← decodeNat0 r5
  let (x0, r7)  ← decodeNat0 r6
  let (x1, r8)  ← decodeNat0 r7
  let (x2, r9)  ← decodeNat0 r8
  let (x3, r10) ← decodeNat0 r9
  some ({ op := opv, subOp := sop, carrier := car, dslTier := dtr,
          varIdx := vix, litMag := lmg, c0 := x0, c1 := x1, c2 := x2, c3 := x3 }, r10)

theorem decodePhysNode_append (n : PhysNodeCode) (hn : ValidPhysNode n) (rest : Bits) :
    decodePhysNode (encodePhysNode n ++ rest) = some (n, rest) := by
  rcases hn with ⟨hop, hsop, hcar, hdtr⟩
  simp only [encodePhysNode, decodePhysNode, List.append_assoc]
  rw [decodeUint_encodeUint_append 4 n.op hop]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 n.subOp hsop]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 n.carrier hcar]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 1 n.dslTier hdtr]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append n.varIdx]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append n.litMag]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append n.c0]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append n.c1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append n.c2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append n.c3]

def encodePhysListElems : List PhysNodeCode → Bits
  | []      => []
  | x :: xs => encodePhysNode x ++ encodePhysListElems xs

def decodePhysListElems : Nat → Bits → Option (List PhysNodeCode × Bits)
  | 0, bs     => some ([], bs)
  | k + 1, bs => do
      let (x, r1)  ← decodePhysNode bs
      let (xs, r2) ← decodePhysListElems k r1
      some (x :: xs, r2)

theorem decodePhysListElems_append (xs : List PhysNodeCode) (hxs : ∀ x ∈ xs, ValidPhysNode x) (rest : Bits) :
    decodePhysListElems xs.length (encodePhysListElems xs ++ rest) = some (xs, rest) := by
  induction xs with
  | nil => simp [encodePhysListElems, decodePhysListElems]
  | cons hd tl ih =>
    have hhd : ValidPhysNode hd := hxs hd (by simp)
    have htl : ∀ y ∈ tl, ValidPhysNode y := fun y hy => hxs y (by simp [hy])
    simp only [List.length_cons, encodePhysListElems, List.append_assoc, decodePhysListElems]
    rw [decodePhysNode_append hd hhd]
    dsimp only [Bind.bind, Option.bind]
    rw [ih htl]

def encodePhysList (xs : List PhysNodeCode) : Bits :=
  encodeNat0 xs.length ++ encodePhysListElems xs

def decodePhysList (bs : Bits) : Option (List PhysNodeCode × Bits) := do
  let (n, r1) ← decodeNat0 bs
  decodePhysListElems n r1

theorem decodePhysList_append (xs : List PhysNodeCode) (hxs : ∀ x ∈ xs, ValidPhysNode x) (rest : Bits) :
    decodePhysList (encodePhysList xs ++ rest) = some (xs, rest) := by
  simp only [encodePhysList, decodePhysList, List.append_assoc]
  rw [decodeNat0_encodeNat0_append xs.length]
  dsimp only [Bind.bind, Option.bind]
  exact decodePhysListElems_append xs hxs rest

theorem phys_list_prefix_free (a b : List PhysNodeCode)
    (ha : ∀ x ∈ a, ValidPhysNode x) (hb : ∀ x ∈ b, ValidPhysNode x)
    (t1 t2 : Bits) (heq : encodePhysList a ++ t1 = encodePhysList b ++ t2) :
    a = b ∧ t1 = t2 := by
  have d1 := decodePhysList_append a ha t1
  have d2 := decodePhysList_append b hb t2
  rw [heq] at d1
  rw [d1] at d2
  injection d2 with hp
  injection hp with hab ht
  exact ⟨hab, ht⟩

#print axioms decodePhysNode_append
#print axioms decodePhysList_append
#print axioms phys_list_prefix_free

end FNPhysKraftCodec
