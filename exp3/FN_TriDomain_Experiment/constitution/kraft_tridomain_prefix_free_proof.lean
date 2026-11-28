/-
  FN-PhysX v2.1 Tri-Domain Prefix-Free Schema & Carrier Adapter Codec
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNTriDomainKraftCodec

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
    subst hv0; simp [encodeUint, decodeUint]
  | succ k ih =>
    simp only [encodeUint, List.append_assoc, List.cons_append, List.nil_append]
    have hpow : 2 ^ (k + 1) = 2 * 2 ^ k := by rw [Nat.pow_succ, Nat.mul_comm]
    have hdiv : v / 2 < 2 ^ k := by omega
    rw [decodeUint, ih (v / 2) hdiv]
    dsimp only [Bind.bind, Option.bind]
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
  rw [hsum] at hres; simpa [encodeGamma, List.append_assoc] using hres

def encodeNat0 (n : Nat) : Bits := encodeGamma (n + 1)
def decodeNat0 (bs : Bits) : Option (Nat × Bits) :=
  match decodeGammaCountZeros 0 bs with
  | none          => none
  | some (m, rst) => if m = 0 then none else some (m - 1, rst)

theorem decodeNat0_encodeNat0_append (n : Nat) (rest : Bits) :
    decodeNat0 (encodeNat0 n ++ rest) = some (n, rest) := by
  have hn : 1 ≤ n + 1 := by omega
  simp only [encodeNat0, decodeNat0]
  rw [decodeGamma_encodeGamma_append (n + 1) hn rest]; simp

structure SchemaBindingCode where
  schemaOrganId   : Nat
  targetCarrier   : Nat -- 0..3
  absTier         : Nat -- 0..3 (T0..T3)
  paramDim        : Nat -- 1..4
  sufficientMask  : Nat -- 0..63
  minimalCertified : Nat -- 0..1
  relMask         : Nat -- 0..7 (multi-label R1, R2, R3)
  deriving DecidableEq, Repr

def ValidSchemaBinding (s : SchemaBindingCode) : Prop :=
  s.targetCarrier < 4 ∧ s.absTier < 4 ∧ s.paramDim < 8 ∧ s.sufficientMask < 64 ∧
  s.minimalCertified < 2 ∧ s.relMask < 8

def encodeSchemaBinding (s : SchemaBindingCode) : Bits :=
  encodeNat0 s.schemaOrganId ++ encodeUint 2 s.targetCarrier ++ encodeUint 2 s.absTier ++
  encodeUint 3 s.paramDim ++ encodeUint 6 s.sufficientMask ++ encodeUint 1 s.minimalCertified ++
  encodeUint 3 s.relMask

def decodeSchemaBinding (bs : Bits) : Option (SchemaBindingCode × Bits) := do
  let (sid, r1) ← decodeNat0 bs
  let (tc, r2)  ← decodeUint 2 r1
  let (atp, r3) ← decodeUint 2 r2
  let (pd, r4)  ← decodeUint 3 r3
  let (sm, r5)  ← decodeUint 6 r4
  let (mc, r6)  ← decodeUint 1 r5
  let (rm, r7)  ← decodeUint 3 r6
  some ({ schemaOrganId := sid, targetCarrier := tc, absTier := atp, paramDim := pd,
          sufficientMask := sm, minimalCertified := mc, relMask := rm }, r7)

theorem decodeSchemaBinding_append (s : SchemaBindingCode) (hs : ValidSchemaBinding s) (rest : Bits) :
    decodeSchemaBinding (encodeSchemaBinding s ++ rest) = some (s, rest) := by
  rcases hs with ⟨htc, hat, hpd, hsm, hmc, hrm⟩
  simp only [encodeSchemaBinding, decodeSchemaBinding, List.append_assoc]
  rw [decodeNat0_encodeNat0_append s.schemaOrganId]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 s.targetCarrier htc]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 s.absTier hat]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 3 s.paramDim hpd]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 6 s.sufficientMask hsm]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 1 s.minimalCertified hmc]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 3 s.relMask hrm]

theorem schema_binding_prefix_free (a b : SchemaBindingCode)
    (ha : ValidSchemaBinding a) (hb : ValidSchemaBinding b)
    (t1 t2 : Bits) (heq : encodeSchemaBinding a ++ t1 = encodeSchemaBinding b ++ t2) :
    a = b ∧ t1 = t2 := by
  have d1 := decodeSchemaBinding_append a ha t1
  have d2 := decodeSchemaBinding_append b hb t2
  rw [heq] at d1
  rw [d1] at d2
  injection d2 with hp
  injection hp with hab ht
  exact ⟨hab, ht⟩

#print axioms decodeSchemaBinding_append
#print axioms schema_binding_prefix_free

end FNTriDomainKraftCodec
