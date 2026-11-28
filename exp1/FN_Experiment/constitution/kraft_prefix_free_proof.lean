/-
  FN-v2.3-Final Exact 1-to-1 Full-State Prefix-Free Kraft Codec Proof
  Bare Lean 4.36.0: 0 `import`, 0 `sorry`, `-DwarningAsError=true`.
  Covers ALL 14 OrganomeState sections field-for-field matching C++ encode_full_organome bit-for-bit:
  QuotientCode, CounterexampleCode, ProvenanceCode, BudgetEntryCode, NegTransferCode,
  LearnerEdgeCode, and 11x 10-bit opWeights are all explicitly modeled without ByteList shortcuts.
-/

namespace FNKraftCodec

abbrev Bits := List Bool

def encodeUint : Nat → Nat → Bits
  | 0, _ => []
  | w + 1, v => encodeUint w (v / 2) ++ [decide (v % 2 = 1)]

def decodeUint : Nat → Bits → Option (Nat × Bits)
  | 0, bs => some (0, bs)
  | w + 1, bs => do
      let (hi, rem1) ← decodeUint w bs
      match rem1 with
      | [] => none
      | b :: rem2 => some (hi * 2 + (if b then 1 else 0), rem2)

theorem decodeUint_encodeUint_append (w v : Nat) (hv : v < 2 ^ w) (rest : Bits) :
    decodeUint w (encodeUint w v ++ rest) = some (v, rest) := by
  induction w generalizing v rest with
  | zero =>
    have hv0 : v = 0 := by
      have : 2 ^ 0 = 1 := rfl
      omega
    subst hv0
    simp [encodeUint, decodeUint]
  | succ k ih =>
    simp only [encodeUint, List.append_assoc, List.cons_append, List.nil_append]
    have hpow : 2 ^ (k + 1) = 2 * 2 ^ k := by
      rw [Nat.pow_succ, Nat.mul_comm]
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

def bitLenFuel : Nat → Nat → Nat
  | 0, _ => 0
  | f + 1, n => if n ≤ 1 then 0 else 1 + bitLenFuel f (n / 2)

def bitLenPosWf (n : Nat) : Nat :=
  if n ≤ 1 then 0 else 1 + bitLenPosWf (n / 2)
termination_by n
decreasing_by omega

theorem bitLenPosWf_one : bitLenPosWf 1 = 0 := by simp [bitLenPosWf]

theorem bitLenPosWf_succ (n : Nat) (hn : 2 ≤ n) :
    bitLenPosWf n = 1 + bitLenPosWf (n / 2) := by
  rw [bitLenPosWf]
  have hnot : ¬ (n ≤ 1) := by omega
  simp [hnot]

theorem bitLenFuel_eq_wf (f n : Nat) (hf : n < 2 ^ f) :
    bitLenFuel f n = bitLenPosWf n := by
  induction f generalizing n with
  | zero =>
    have hz : 2 ^ 0 = 1 := rfl
    have hn0 : n = 0 := by omega
    subst hn0; simp [bitLenFuel, bitLenPosWf]
  | succ m ih =>
    simp only [bitLenFuel]
    by_cases h1 : n ≤ 1
    · simp only [h1, ↓reduceIte]; rw [bitLenPosWf]; simp [h1]
    · simp only [h1, ↓reduceIte]
      have hpow : 2 ^ (m + 1) = 2 * 2 ^ m := by rw [Nat.pow_succ, Nat.mul_comm]
      have hd : n / 2 < 2 ^ m := by omega
      rw [ih (n / 2) hd, bitLenPosWf_succ n (by omega)]

def bitLenPos (n : Nat) : Nat :=
  if n < 18446744073709551616 then bitLenFuel 65 n else bitLenPosWf n

theorem bitLenPos_eq_wf (n : Nat) : bitLenPos n = bitLenPosWf n := by
  unfold bitLenPos
  by_cases hlt : n < 18446744073709551616
  · simp only [hlt, ↓reduceIte]
    have hp : (18446744073709551616 : Nat) ≤ 2 ^ 65 := by decide
    exact bitLenFuel_eq_wf 65 n (by omega)
  · simp only [hlt, ↓reduceIte]

theorem bitLenPos_one : bitLenPos 1 = 0 := by rw [bitLenPos_eq_wf, bitLenPosWf_one]

theorem bitLenPos_succ (n : Nat) (hn : 2 ≤ n) :
    bitLenPos n = 1 + bitLenPos (n / 2) := by
  rw [bitLenPos_eq_wf, bitLenPos_eq_wf, bitLenPosWf_succ n hn]

theorem two_pow_bitLenPos_bounds : ∀ (n : Nat), 1 ≤ n →
    2 ^ bitLenPos n ≤ n ∧ n < 2 ^ (bitLenPos n + 1) := by
  intro n hn
  induction n using Nat.strongRecOn with
  | ind n ih =>
    by_cases h1 : n = 1
    · subst h1
      simp [bitLenPos_one]
    · have hn2 : 2 ≤ n := by omega
      have hdiv1 : 1 ≤ n / 2 := by omega
      have hdivlt : n / 2 < n := by omega
      have ⟨hl, hr⟩ := ih (n / 2) hdivlt hdiv1
      rw [bitLenPos_succ n hn2]
      have hpa : 2 ^ (1 + bitLenPos (n / 2)) = 2 * 2 ^ bitLenPos (n / 2) := by
        rw [Nat.pow_add, Nat.pow_one]
      have hpb : 2 ^ (1 + bitLenPos (n / 2) + 1) = 2 * 2 ^ (bitLenPos (n / 2) + 1) := by
        have : 1 + bitLenPos (n / 2) + 1 = 1 + (bitLenPos (n / 2) + 1) := by omega
        rw [this, Nat.pow_add, Nat.pow_one]
      rw [hpa, hpb]
      omega

def replicateFalse : Nat → Bits
  | 0 => []
  | k + 1 => false :: replicateFalse k

def encodeGamma (n : Nat) : Bits :=
  let k := bitLenPos n
  replicateFalse k ++ [true] ++ encodeUint k (n - 2 ^ k)

def decodeGammaCountZeros : Nat → Bits → Option (Nat × Bits)
  | _, [] => none
  | acc, false :: rem => decodeGammaCountZeros (acc + 1) rem
  | acc, true :: rem => do
      let (lo, rest) ← decodeUint acc rem
      some (2 ^ acc + lo, rest)

theorem decodeGammaCountZeros_append (k acc v : Nat) (hv : v < 2 ^ (k + acc)) (rest : Bits) :
    decodeGammaCountZeros acc (replicateFalse k ++ [true] ++ encodeUint (k + acc) v ++ rest) =
      some (2 ^ (k + acc) + v, rest) := by
  induction k generalizing acc v with
  | zero =>
    simp only [replicateFalse, List.nil_append, List.cons_append, Nat.zero_add] at hv ⊢
    rw [decodeGammaCountZeros, decodeUint_encodeUint_append acc v hv rest]
    rfl
  | succ m ih =>
    simp only [replicateFalse, List.cons_append, List.append_assoc]
    rw [decodeGammaCountZeros]
    have heq : m + (acc + 1) = m + 1 + acc := by omega
    have hstep := ih (acc + 1) v (by rw [heq]; exact hv)
    simpa only [heq, List.append_assoc, List.cons_append, List.nil_append] using hstep

theorem decodeGamma_encodeGamma_append (n : Nat) (hn : 1 ≤ n) (rest : Bits) :
    decodeGammaCountZeros 0 (encodeGamma n ++ rest) = some (n, rest) := by
  have ⟨hl, hr⟩ := two_pow_bitLenPos_bounds n hn
  have hpow : 2 ^ (bitLenPos n + 1) = 2 * 2 ^ bitLenPos n := by
    rw [Nat.pow_succ, Nat.mul_comm]
  have hv : n - 2 ^ bitLenPos n < 2 ^ (bitLenPos n + 0) := by
    simp only [Nat.add_zero]
    omega
  have hres := decodeGammaCountZeros_append (bitLenPos n) 0 (n - 2 ^ bitLenPos n) hv rest
  simp only [Nat.add_zero] at hres
  have hsum : 2 ^ bitLenPos n + (n - 2 ^ bitLenPos n) = n := by omega
  rw [hsum] at hres
  simpa [encodeGamma, List.append_assoc] using hres

def encodeNat0 (n : Nat) : Bits := encodeGamma (n + 1)

def decodeNat0 (bs : Bits) : Option (Nat × Bits) :=
  match decodeGammaCountZeros 0 bs with
  | none => none
  | some (m, rest) => if m = 0 then none else some (m - 1, rest)

theorem decodeNat0_encodeNat0_append (n : Nat) (rest : Bits) :
    decodeNat0 (encodeNat0 n ++ rest) = some (n, rest) := by
  simp only [encodeNat0, decodeNat0]
  rw [decodeGamma_encodeGamma_append (n + 1) (by omega) rest]
  simp

def encodeInt (z : Int) : Bits :=
  match z with
  | .ofNat 0 => [false]
  | .ofNat (k + 1) => [true, false] ++ encodeGamma (k + 1)
  | .negSucc k => [true, true] ++ encodeGamma (k + 1)

def decodeInt : Bits → Option (Int × Bits)
  | false :: rest => some (0, rest)
  | true :: false :: rest =>
      match decodeGammaCountZeros 0 rest with
      | some (n, r) => some (Int.ofNat n, r)
      | none => none
  | true :: true :: rest =>
      match decodeGammaCountZeros 0 rest with
      | some (n, r) => some (-Int.ofNat n, r)
      | none => none
  | _ => none

theorem decodeInt_encodeInt_append (z : Int) (rest : Bits) :
    decodeInt (encodeInt z ++ rest) = some (z, rest) := by
  cases z with
  | ofNat n =>
    cases n with
    | zero => simp [encodeInt, decodeInt]
    | succ k =>
      simp only [encodeInt, List.cons_append, List.nil_append, decodeInt]
      rw [decodeGamma_encodeGamma_append (k + 1) (by omega) rest]
  | negSucc k =>
    simp only [encodeInt, List.cons_append, List.nil_append, decodeInt]
    rw [decodeGamma_encodeGamma_append (k + 1) (by omega) rest]
    rfl

def encodeListAux {α : Type} (ea : α → Bits) : List α → Bits
  | [] => []
  | x :: xs => ea x ++ encodeListAux ea xs

def decodeListN {α : Type} (da : Bits → Option (α × Bits)) : Nat → Bits → Option (List α × Bits)
  | 0, bs => some ([], bs)
  | n + 1, bs => do
      let (x, r1) ← da bs
      let (xs, r2) ← decodeListN da n r1
      some (x :: xs, r2)

theorem decodeListN_append {α : Type}
    {ea : α → Bits} {da : Bits → Option (α × Bits)} {P : α → Prop}
    (h_elem : ∀ x, P x → ∀ rest, da (ea x ++ rest) = some (x, rest))
    (xs : List α) (hxs : ∀ x ∈ xs, P x) (rest : Bits) :
    decodeListN da xs.length (encodeListAux ea xs ++ rest) = some (xs, rest) := by
  induction xs generalizing rest with
  | nil => simp [encodeListAux, decodeListN]
  | cons y ys ih =>
    have hy : P y := hxs y (by simp)
    have hys : ∀ x ∈ ys, P x := fun x hx => hxs x (by simp [hx])
    simp only [List.length_cons, encodeListAux, List.append_assoc, decodeListN]
    rw [h_elem y hy (encodeListAux ea ys ++ rest)]
    dsimp only [Bind.bind, Option.bind]
    rw [ih hys rest]

def encodeList {α : Type} (ea : α → Bits) (xs : List α) : Bits :=
  encodeNat0 xs.length ++ encodeListAux ea xs

def decodeList {α : Type} (da : Bits → Option (α × Bits)) (bs : Bits) : Option (List α × Bits) := do
  let (len, r1) ← decodeNat0 bs
  decodeListN da len r1

theorem decodeList_append {α : Type}
    {ea : α → Bits} {da : Bits → Option (α × Bits)} {P : α → Prop}
    (h_elem : ∀ x, P x → ∀ rest, da (ea x ++ rest) = some (x, rest))
    (xs : List α) (hxs : ∀ x ∈ xs, P x) (rest : Bits) :
    decodeList da (encodeList ea xs ++ rest) = some (xs, rest) := by
  simp only [encodeList, decodeList, List.append_assoc]
  rw [decodeNat0_encodeNat0_append xs.length (encodeListAux ea xs ++ rest)]
  exact decodeListN_append h_elem xs hxs rest

abbrev ByteList := List Nat

def ValidBytes (bs : ByteList) : Prop := ∀ b ∈ bs, b < 256

def encodeBytes (bs : ByteList) : Bits := encodeList (encodeUint 8) bs
def decodeBytes (bits : Bits) : Option (ByteList × Bits) := decodeList (decodeUint 8) bits

theorem decodeBytes_append (bs : ByteList) (hbs : ValidBytes bs) (rest : Bits) :
    decodeBytes (encodeBytes bs ++ rest) = some (bs, rest) := by
  exact decodeList_append (fun b hb r => decodeUint_encodeUint_append 8 b hb r) bs hbs rest

def ValidU64 (x : Nat) : Prop := x < 2 ^ 64

structure AstNodeCode where
  op      : Nat
  aux     : Nat
  organId : Int
  litVal  : Int
  c0      : Int
  c1      : Int
  c2      : Int
  c3      : Int
  deriving DecidableEq, Repr

def ValidAstNode (n : AstNodeCode) : Prop := n.op < 16 ∧ n.aux < 256

def encodeAstNode (n : AstNodeCode) : Bits :=
  encodeUint 4 n.op ++ encodeUint 8 n.aux ++ encodeInt n.organId ++
  encodeInt n.litVal ++ encodeInt n.c0 ++ encodeInt n.c1 ++ encodeInt n.c2 ++ encodeInt n.c3

def decodeAstNode (bs : Bits) : Option (AstNodeCode × Bits) := do
  let (op, r1) ← decodeUint 4 bs
  let (aux, r2) ← decodeUint 8 r1
  let (oid, r3) ← decodeInt r2
  let (lv, r4) ← decodeInt r3
  let (c0, r5) ← decodeInt r4
  let (c1, r6) ← decodeInt r5
  let (c2, r7) ← decodeInt r6
  let (c3, r8) ← decodeInt r7
  some ({ op := op, aux := aux, organId := oid, litVal := lv, c0 := c0, c1 := c1, c2 := c2, c3 := c3 }, r8)

theorem decodeAstNode_append (n : AstNodeCode) (hn : ValidAstNode n) (rest : Bits) :
    decodeAstNode (encodeAstNode n ++ rest) = some (n, rest) := by
  rcases hn with ⟨hop, haux⟩
  simp only [encodeAstNode, decodeAstNode, List.append_assoc]
  rw [decodeUint_encodeUint_append 4 n.op hop]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 8 n.aux haux]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.organId]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.litVal]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c0]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c3]

structure AstProgCode where
  nodes       : List AstNodeCode
  root        : Int
  paramArgc   : Nat
  returnArity : Nat
  deriving DecidableEq, Repr

def ValidAstProg (p : AstProgCode) : Prop :=
  p.paramArgc < 16 ∧ p.returnArity < 8 ∧ (∀ n ∈ p.nodes, ValidAstNode n)

def encodeAstProg (p : AstProgCode) : Bits :=
  encodeList encodeAstNode p.nodes ++ encodeInt p.root ++
  encodeUint 4 p.paramArgc ++ encodeUint 3 p.returnArity

def decodeAstProg (bs : Bits) : Option (AstProgCode × Bits) := do
  let (ns, r1) ← decodeList decodeAstNode bs
  let (rt, r2) ← decodeInt r1
  let (pa, r3) ← decodeUint 4 r2
  let (ra, r4) ← decodeUint 3 r3
  some ({ nodes := ns, root := rt, paramArgc := pa, returnArity := ra }, r4)

theorem decodeAstProg_append (p : AstProgCode) (hp : ValidAstProg p) (rest : Bits) :
    decodeAstProg (encodeAstProg p ++ rest) = some (p, rest) := by
  rcases hp with ⟨hpa, hra, hns⟩
  simp only [encodeAstProg, decodeAstProg, List.append_assoc]
  rw [decodeList_append decodeAstNode_append p.nodes hns]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append p.root]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 p.paramArgc hpa]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 3 p.returnArity hra]

structure OrganFullCode where
  id         : Nat
  name       : ByteList
  ast        : AstProgCode
  birthEpoch : Nat
  birthStage : ByteList
  birthEvent : ByteList
  origin     : ByteList
  astSha     : ByteList
  payloadSha : ByteList
  codeBits   : Nat
  deriving DecidableEq, Repr

def ValidOrganFull (o : OrganFullCode) : Prop :=
  ValidBytes o.name ∧ ValidAstProg o.ast ∧ ValidBytes o.birthStage ∧ ValidBytes o.birthEvent ∧
  ValidBytes o.origin ∧ ValidBytes o.astSha ∧ ValidBytes o.payloadSha ∧ ValidU64 o.codeBits

def encodeOrganFull (o : OrganFullCode) : Bits :=
  encodeNat0 o.id ++ encodeBytes o.name ++ encodeAstProg o.ast ++ encodeNat0 o.birthEpoch ++
  encodeBytes o.birthStage ++ encodeBytes o.birthEvent ++ encodeBytes o.origin ++
  encodeBytes o.astSha ++ encodeBytes o.payloadSha ++ encodeUint 64 o.codeBits

def decodeOrganFull (bs : Bits) : Option (OrganFullCode × Bits) := do
  let (oid, r1) ← decodeNat0 bs
  let (nm, r2) ← decodeBytes r1
  let (ast, r3) ← decodeAstProg r2
  let (be, r4) ← decodeNat0 r3
  let (bst, r5) ← decodeBytes r4
  let (bev, r6) ← decodeBytes r5
  let (org, r7) ← decodeBytes r6
  let (ash, r8) ← decodeBytes r7
  let (psh, r9) ← decodeBytes r8
  let (cb, r10) ← decodeUint 64 r9
  some ({ id := oid, name := nm, ast := ast, birthEpoch := be, birthStage := bst,
          birthEvent := bev, origin := org, astSha := ash, payloadSha := psh, codeBits := cb }, r10)

theorem decodeOrganFull_append (o : OrganFullCode) (ho : ValidOrganFull o) (rest : Bits) :
    decodeOrganFull (encodeOrganFull o ++ rest) = some (o, rest) := by
  rcases ho with ⟨h1, h2, h3, h4, h5, h6, h7, h8⟩
  simp only [encodeOrganFull, decodeOrganFull, List.append_assoc]
  rw [decodeNat0_encodeNat0_append o.id]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append o.name h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append o.ast h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append o.birthEpoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append o.birthStage h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append o.birthEvent h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append o.origin h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append o.astSha h6]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append o.payloadSha h7]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 o.codeBits h8]

structure ProofCertCode where
  certId    : ByteList
  subjType  : ByteList
  subjId    : Nat
  astSha    : ByteList
  flags4    : Nat
  tickBound : Nat
  guard     : ByteList
  theoremNm : ByteList
  flags2    : Nat
  epoch     : Nat
  certSha   : ByteList
  deriving DecidableEq, Repr

def ValidProofCert (c : ProofCertCode) : Prop :=
  ValidBytes c.certId ∧ ValidBytes c.subjType ∧ ValidBytes c.astSha ∧
  c.flags4 < 16 ∧ ValidU64 c.tickBound ∧ ValidBytes c.guard ∧
  ValidBytes c.theoremNm ∧ c.flags2 < 4 ∧ ValidBytes c.certSha

def encodeProofCert (c : ProofCertCode) : Bits :=
  encodeBytes c.certId ++ encodeBytes c.subjType ++ encodeNat0 c.subjId ++ encodeBytes c.astSha ++
  encodeUint 4 c.flags4 ++ encodeUint 64 c.tickBound ++ encodeBytes c.guard ++
  encodeBytes c.theoremNm ++ encodeUint 2 c.flags2 ++ encodeNat0 c.epoch ++ encodeBytes c.certSha

def decodeProofCert (bs : Bits) : Option (ProofCertCode × Bits) := do
  let (cid, r1) ← decodeBytes bs
  let (st, r2) ← decodeBytes r1
  let (sid, r3) ← decodeNat0 r2
  let (ash, r4) ← decodeBytes r3
  let (f4, r5) ← decodeUint 4 r4
  let (tb, r6) ← decodeUint 64 r5
  let (gd, r7) ← decodeBytes r6
  let (thm, r8) ← decodeBytes r7
  let (f2, r9) ← decodeUint 2 r8
  let (ep, r10) ← decodeNat0 r9
  let (csh, r11) ← decodeBytes r10
  some ({ certId := cid, subjType := st, subjId := sid, astSha := ash, flags4 := f4,
          tickBound := tb, guard := gd, theoremNm := thm, flags2 := f2, epoch := ep, certSha := csh }, r11)

theorem decodeProofCert_append (c : ProofCertCode) (hc : ValidProofCert c) (rest : Bits) :
    decodeProofCert (encodeProofCert c ++ rest) = some (c, rest) := by
  rcases hc with ⟨h1, h2, h3, h4, h5, h6, h7, h8, h9⟩
  simp only [encodeProofCert, decodeProofCert, List.append_assoc]
  rw [decodeBytes_append c.certId h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append c.subjType h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append c.subjId]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append c.astSha h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 c.flags4 h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 c.tickBound h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append c.guard h6]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append c.theoremNm h7]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 c.flags2 h8]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append c.epoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append c.certSha h9]

structure LineageCode where
  seqNo  : Nat
  evId   : ByteList
  parent : Int
  child  : Int
  rel    : ByteList
  epoch  : Nat
  deriving DecidableEq, Repr

def ValidLineage (l : LineageCode) : Prop := ValidBytes l.evId ∧ ValidBytes l.rel

def encodeLineage (l : LineageCode) : Bits :=
  encodeNat0 l.seqNo ++ encodeBytes l.evId ++ encodeInt l.parent ++
  encodeInt l.child ++ encodeBytes l.rel ++ encodeNat0 l.epoch

def decodeLineage (bs : Bits) : Option (LineageCode × Bits) := do
  let (sn, r1) ← decodeNat0 bs
  let (ev, r2) ← decodeBytes r1
  let (pa, r3) ← decodeInt r2
  let (ch, r4) ← decodeInt r3
  let (rl, r5) ← decodeBytes r4
  let (ep, r6) ← decodeNat0 r5
  some ({ seqNo := sn, evId := ev, parent := pa, child := ch, rel := rl, epoch := ep }, r6)

theorem decodeLineage_append (l : LineageCode) (hl : ValidLineage l) (rest : Bits) :
    decodeLineage (encodeLineage l ++ rest) = some (l, rest) := by
  rcases hl with ⟨h1, h2⟩
  simp only [encodeLineage, decodeLineage, List.append_assoc]
  rw [decodeNat0_encodeNat0_append l.seqNo]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append l.evId h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append l.parent]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append l.child]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append l.rel h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append l.epoch]

structure StatusFullCode where
  organId      : Nat
  state        : Nat
  supersededBy : Int
  updatedEpoch : Nat
  updatedEv    : ByteList
  deriving DecidableEq, Repr

def ValidStatusFull (s : StatusFullCode) : Prop := s.state < 4 ∧ ValidBytes s.updatedEv

def encodeStatusFull (s : StatusFullCode) : Bits :=
  encodeNat0 s.organId ++ encodeUint 2 s.state ++ encodeInt s.supersededBy ++
  encodeNat0 s.updatedEpoch ++ encodeBytes s.updatedEv

def decodeStatusFull (bs : Bits) : Option (StatusFullCode × Bits) := do
  let (oid, r1) ← decodeNat0 bs
  let (st, r2) ← decodeUint 2 r1
  let (sb, r3) ← decodeInt r2
  let (ue, r4) ← decodeNat0 r3
  let (uv, r5) ← decodeBytes r4
  some ({ organId := oid, state := st, supersededBy := sb, updatedEpoch := ue, updatedEv := uv }, r5)

theorem decodeStatusFull_append (s : StatusFullCode) (hs : ValidStatusFull s) (rest : Bits) :
    decodeStatusFull (encodeStatusFull s ++ rest) = some (s, rest) := by
  rcases hs with ⟨h1, h2⟩
  simp only [encodeStatusFull, decodeStatusFull, List.append_assoc]
  rw [decodeNat0_encodeNat0_append s.organId]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 s.state h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append s.supersededBy]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append s.updatedEpoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append s.updatedEv h2]

structure RouteFullCode where
  taskIdx     : Nat
  taskName    : ByteList
  activeOrg   : Int
  fallbackOrg : Int
  updatedEp   : Nat
  updatedEv   : ByteList
  deriving DecidableEq, Repr

def ValidRouteFull (rt : RouteFullCode) : Prop := ValidBytes rt.taskName ∧ ValidBytes rt.updatedEv

def encodeRouteFull (rt : RouteFullCode) : Bits :=
  encodeNat0 rt.taskIdx ++ encodeBytes rt.taskName ++ encodeInt rt.activeOrg ++
  encodeInt rt.fallbackOrg ++ encodeNat0 rt.updatedEp ++ encodeBytes rt.updatedEv

def decodeRouteFull (bs : Bits) : Option (RouteFullCode × Bits) := do
  let (ti, r1) ← decodeNat0 bs
  let (tn, r2) ← decodeBytes r1
  let (ao, r3) ← decodeInt r2
  let (fo, r4) ← decodeInt r3
  let (ue, r5) ← decodeNat0 r4
  let (uv, r6) ← decodeBytes r5
  some ({ taskIdx := ti, taskName := tn, activeOrg := ao, fallbackOrg := fo, updatedEp := ue, updatedEv := uv }, r6)

theorem decodeRouteFull_append (rt : RouteFullCode) (hrt : ValidRouteFull rt) (rest : Bits) :
    decodeRouteFull (encodeRouteFull rt ++ rest) = some (rt, rest) := by
  rcases hrt with ⟨h1, h2⟩
  simp only [encodeRouteFull, decodeRouteFull, List.append_assoc]
  rw [decodeNat0_encodeNat0_append rt.taskIdx]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append rt.taskName h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append rt.activeOrg]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append rt.fallbackOrg]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append rt.updatedEp]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append rt.updatedEv h2]

structure LawFullCode where
  id         : Nat
  name       : ByteList
  active     : Nat
  numHoles   : Nat
  guard      : AstProgCode
  pattern    : AstProgCode
  repl       : AstProgCode
  birthEpoch : Nat
  birthEv    : ByteList
  origin     : ByteList
  theoremNm  : ByteList
  codeBits   : Nat
  deriving DecidableEq, Repr

def ValidLawFull (l : LawFullCode) : Prop :=
  ValidBytes l.name ∧ l.active < 2 ∧ l.numHoles < 16 ∧ ValidAstProg l.guard ∧ ValidAstProg l.pattern ∧
  ValidAstProg l.repl ∧ ValidBytes l.birthEv ∧ ValidBytes l.origin ∧ ValidBytes l.theoremNm ∧ ValidU64 l.codeBits

def encodeLawFull (l : LawFullCode) : Bits :=
  encodeNat0 l.id ++ encodeBytes l.name ++ encodeUint 1 l.active ++ encodeUint 4 l.numHoles ++
  encodeAstProg l.guard ++ encodeAstProg l.pattern ++ encodeAstProg l.repl ++ encodeNat0 l.birthEpoch ++
  encodeBytes l.birthEv ++ encodeBytes l.origin ++ encodeBytes l.theoremNm ++ encodeUint 64 l.codeBits

def decodeLawFull (bs : Bits) : Option (LawFullCode × Bits) := do
  let (lid, r1) ← decodeNat0 bs
  let (nm, r2) ← decodeBytes r1
  let (act, r3) ← decodeUint 1 r2
  let (nh, r4) ← decodeUint 4 r3
  let (gd, r5) ← decodeAstProg r4
  let (pt, r6) ← decodeAstProg r5
  let (rp, r7) ← decodeAstProg r6
  let (be, r8) ← decodeNat0 r7
  let (bev, r9) ← decodeBytes r8
  let (org, r10) ← decodeBytes r9
  let (thm, r11) ← decodeBytes r10
  let (cb, r12) ← decodeUint 64 r11
  some ({ id := lid, name := nm, active := act, numHoles := nh, guard := gd, pattern := pt,
          repl := rp, birthEpoch := be, birthEv := bev, origin := org, theoremNm := thm, codeBits := cb }, r12)

theorem decodeLawFull_append (l : LawFullCode) (hl : ValidLawFull l) (rest : Bits) :
    decodeLawFull (encodeLawFull l ++ rest) = some (l, rest) := by
  rcases hl with ⟨h1, h2, h3, h4, h5, h6, h7, h8, h9, h10⟩
  simp only [encodeLawFull, decodeLawFull, List.append_assoc]
  rw [decodeNat0_encodeNat0_append l.id]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append l.name h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 1 l.active h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 l.numHoles h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append l.guard h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append l.pattern h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append l.repl h6]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append l.birthEpoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append l.birthEv h7]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append l.origin h8]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append l.theoremNm h9]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 l.codeBits h10]

structure LearnerOrganCode where
  id         : Nat
  label      : ByteList
  role       : Nat
  ast        : AstProgCode
  state      : Nat
  birthEpoch : Nat
  birthEv    : ByteList
  astSha     : ByteList
  deriving DecidableEq, Repr

def ValidLearnerOrgan (lo : LearnerOrganCode) : Prop :=
  ValidBytes lo.label ∧ lo.role < 4 ∧ ValidAstProg lo.ast ∧ lo.state < 4 ∧
  ValidBytes lo.birthEv ∧ ValidBytes lo.astSha

def encodeLearnerOrgan (lo : LearnerOrganCode) : Bits :=
  encodeNat0 lo.id ++ encodeBytes lo.label ++ encodeUint 2 lo.role ++ encodeAstProg lo.ast ++
  encodeUint 2 lo.state ++ encodeNat0 lo.birthEpoch ++ encodeBytes lo.birthEv ++ encodeBytes lo.astSha

def decodeLearnerOrgan (bs : Bits) : Option (LearnerOrganCode × Bits) := do
  let (oid, r1) ← decodeNat0 bs
  let (lb, r2) ← decodeBytes r1
  let (rl, r3) ← decodeUint 2 r2
  let (ast, r4) ← decodeAstProg r3
  let (st, r5) ← decodeUint 2 r4
  let (be, r6) ← decodeNat0 r5
  let (bev, r7) ← decodeBytes r6
  let (ash, r8) ← decodeBytes r7
  some ({ id := oid, label := lb, role := rl, ast := ast, state := st,
          birthEpoch := be, birthEv := bev, astSha := ash }, r8)

theorem decodeLearnerOrgan_append (lo : LearnerOrganCode) (hlo : ValidLearnerOrgan lo) (rest : Bits) :
    decodeLearnerOrgan (encodeLearnerOrgan lo ++ rest) = some (lo, rest) := by
  rcases hlo with ⟨h1, h2, h3, h4, h5, h6⟩
  simp only [encodeLearnerOrgan, decodeLearnerOrgan, List.append_assoc]
  rw [decodeNat0_encodeNat0_append lo.id]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append lo.label h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 lo.role h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append lo.ast h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 lo.state h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append lo.birthEpoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append lo.birthEv h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append lo.astSha h6]

structure LearnerEdgeCode where
  fromId  : Nat
  toId    : Nat
  channel : ByteList
  deriving DecidableEq, Repr

def ValidLearnerEdge (e : LearnerEdgeCode) : Prop := ValidBytes e.channel

def encodeLearnerEdge (e : LearnerEdgeCode) : Bits :=
  encodeNat0 e.fromId ++ encodeNat0 e.toId ++ encodeBytes e.channel

def decodeLearnerEdge (bs : Bits) : Option (LearnerEdgeCode × Bits) := do
  let (fi, r1) ← decodeNat0 bs
  let (ti, r2) ← decodeNat0 r1
  let (ch, r3) ← decodeBytes r2
  some ({ fromId := fi, toId := ti, channel := ch }, r3)

theorem decodeLearnerEdge_append (e : LearnerEdgeCode) (he : ValidLearnerEdge e) (rest : Bits) :
    decodeLearnerEdge (encodeLearnerEdge e ++ rest) = some (e, rest) := by
  simp only [encodeLearnerEdge, decodeLearnerEdge, List.append_assoc]
  rw [decodeNat0_encodeNat0_append e.fromId]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append e.toId]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append e.channel he]

structure LearnerFullCode where
  innateFlags4 : Nat
  organs       : List LearnerOrganCode
  edges        : List LearnerEdgeCode
  seed64       : Nat
  state64      : Nat
  cursor       : Nat
  evalCount64  : Nat
  explored     : List ByteList
  pending      : List ByteList
  stageId      : Nat
  guidanceFlag : Nat
  opWeights    : List Nat
  deriving DecidableEq, Repr

def ValidLearnerFull (lr : LearnerFullCode) : Prop :=
  lr.innateFlags4 < 16 ∧ (∀ o ∈ lr.organs, ValidLearnerOrgan o) ∧
  (∀ e ∈ lr.edges, ValidLearnerEdge e) ∧
  ValidU64 lr.seed64 ∧ ValidU64 lr.state64 ∧ ValidU64 lr.evalCount64 ∧
  (∀ h ∈ lr.explored, ValidBytes h) ∧ (∀ h ∈ lr.pending, ValidBytes h) ∧
  lr.stageId < 16 ∧ lr.guidanceFlag < 2 ∧
  lr.opWeights.length = 11 ∧ (∀ w ∈ lr.opWeights, w < 1024)

def encodeLearnerFull (lr : LearnerFullCode) : Bits :=
  encodeUint 4 lr.innateFlags4 ++ encodeList encodeLearnerOrgan lr.organs ++
  encodeList encodeLearnerEdge lr.edges ++
  encodeUint 64 lr.seed64 ++ encodeUint 64 lr.state64 ++ encodeNat0 lr.cursor ++
  encodeUint 64 lr.evalCount64 ++ encodeList encodeBytes lr.explored ++
  encodeList encodeBytes lr.pending ++ encodeUint 4 lr.stageId ++
  encodeUint 1 lr.guidanceFlag ++ encodeListAux (encodeUint 10) lr.opWeights

def decodeLearnerFull (bs : Bits) : Option (LearnerFullCode × Bits) := do
  let (if4, r1) ← decodeUint 4 bs
  let (os, r2) ← decodeList decodeLearnerOrgan r1
  let (ed, r3) ← decodeList decodeLearnerEdge r2
  let (sd, r4) ← decodeUint 64 r3
  let (st, r5) ← decodeUint 64 r4
  let (cr, r6) ← decodeNat0 r5
  let (ec, r7) ← decodeUint 64 r6
  let (ex, r8) ← decodeList decodeBytes r7
  let (pn, r9) ← decodeList decodeBytes r8
  let (sg, r10) ← decodeUint 4 r9
  let (gf, r11) ← decodeUint 1 r10
  let (ow, r12) ← decodeListN (decodeUint 10) 11 r11
  some ({ innateFlags4 := if4, organs := os, edges := ed, seed64 := sd, state64 := st, cursor := cr,
          evalCount64 := ec, explored := ex, pending := pn, stageId := sg, guidanceFlag := gf,
          opWeights := ow }, r12)

theorem decodeLearnerFull_append (lr : LearnerFullCode) (hlr : ValidLearnerFull lr) (rest : Bits) :
    decodeLearnerFull (encodeLearnerFull lr ++ rest) = some (lr, rest) := by
  rcases hlr with ⟨h1, h2, h3, h4, h5, h6, h7, h8, h9, h10, hlen, hws⟩
  simp only [encodeLearnerFull, decodeLearnerFull, List.append_assoc]
  rw [decodeUint_encodeUint_append 4 lr.innateFlags4 h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeLearnerOrgan_append lr.organs h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeLearnerEdge_append lr.edges h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 lr.seed64 h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 lr.state64 h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append lr.cursor]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 lr.evalCount64 h6]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeBytes_append lr.explored h7]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeBytes_append lr.pending h8]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 lr.stageId h9]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 1 lr.guidanceFlag h10]; dsimp only [Bind.bind, Option.bind]
  rw [← hlen]
  rw [decodeListN_append (fun w hw r => decodeUint_encodeUint_append 10 w hw r) lr.opWeights hws rest]

structure AlgebraCode where
  id        : ByteList
  kind      : ByteList
  dim       : Nat
  mulOps    : Nat
  status    : ByteList
  guard     : ByteList
  eventId   : ByteList
  notes     : ByteList
  deriving DecidableEq, Repr

def ValidAlgebra (a : AlgebraCode) : Prop :=
  ValidBytes a.id ∧ ValidBytes a.kind ∧ ValidBytes a.status ∧
  ValidBytes a.guard ∧ ValidBytes a.eventId ∧ ValidBytes a.notes

def encodeAlgebra (a : AlgebraCode) : Bits :=
  encodeBytes a.id ++ encodeBytes a.kind ++ encodeNat0 a.dim ++ encodeNat0 a.mulOps ++
  encodeBytes a.status ++ encodeBytes a.guard ++ encodeBytes a.eventId ++ encodeBytes a.notes

def decodeAlgebra (bs : Bits) : Option (AlgebraCode × Bits) := do
  let (id, r1) ← decodeBytes bs
  let (kd, r2) ← decodeBytes r1
  let (dm, r3) ← decodeNat0 r2
  let (mo, r4) ← decodeNat0 r3
  let (st, r5) ← decodeBytes r4
  let (gd, r6) ← decodeBytes r5
  let (ev, r7) ← decodeBytes r6
  let (nt, r8) ← decodeBytes r7
  some ({ id := id, kind := kd, dim := dm, mulOps := mo, status := st, guard := gd, eventId := ev, notes := nt }, r8)

theorem decodeAlgebra_append (a : AlgebraCode) (ha : ValidAlgebra a) (rest : Bits) :
    decodeAlgebra (encodeAlgebra a ++ rest) = some (a, rest) := by
  rcases ha with ⟨h1, h2, h3, h4, h5, h6⟩
  simp only [encodeAlgebra, decodeAlgebra, List.append_assoc]
  rw [decodeBytes_append a.id h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append a.kind h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append a.dim]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append a.mulOps]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append a.status h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append a.guard h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append a.eventId h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append a.notes h6]

structure QuotientCode where
  id      : ByteList
  rel     : ByteList
  space   : ByteList
  classes : Nat
  ev      : ByteList
  deriving DecidableEq, Repr

def ValidQuotient (q : QuotientCode) : Prop :=
  ValidBytes q.id ∧ ValidBytes q.rel ∧ ValidBytes q.space ∧ ValidBytes q.ev

def encodeQuotient (q : QuotientCode) : Bits :=
  encodeBytes q.id ++ encodeBytes q.rel ++ encodeBytes q.space ++ encodeNat0 q.classes ++ encodeBytes q.ev

def decodeQuotient (bs : Bits) : Option (QuotientCode × Bits) := do
  let (i, r1) ← decodeBytes bs
  let (rl, r2) ← decodeBytes r1
  let (sp, r3) ← decodeBytes r2
  let (nc, r4) ← decodeNat0 r3
  let (ev, r5) ← decodeBytes r4
  some ({ id := i, rel := rl, space := sp, classes := nc, ev := ev }, r5)

theorem decodeQuotient_append (q : QuotientCode) (hq : ValidQuotient q) (rest : Bits) :
    decodeQuotient (encodeQuotient q ++ rest) = some (q, rest) := by
  rcases hq with ⟨h1, h2, h3, h4⟩
  simp only [encodeQuotient, decodeQuotient, List.append_assoc]
  rw [decodeBytes_append q.id h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append q.rel h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append q.space h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append q.classes]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append q.ev h4]

structure CounterexampleCode where
  evId     : ByteList
  targetId : ByteList
  pred     : ByteList
  witness  : ByteList
  reason   : ByteList
  deriving DecidableEq, Repr

def ValidCounterexample (ce : CounterexampleCode) : Prop :=
  ValidBytes ce.evId ∧ ValidBytes ce.targetId ∧ ValidBytes ce.pred ∧ ValidBytes ce.witness ∧ ValidBytes ce.reason

def encodeCounterexample (ce : CounterexampleCode) : Bits :=
  encodeBytes ce.evId ++ encodeBytes ce.targetId ++ encodeBytes ce.pred ++
  encodeBytes ce.witness ++ encodeBytes ce.reason

def decodeCounterexample (bs : Bits) : Option (CounterexampleCode × Bits) := do
  let (ei, r1) ← decodeBytes bs
  let (ti, r2) ← decodeBytes r1
  let (pr, r3) ← decodeBytes r2
  let (wt, r4) ← decodeBytes r3
  let (rs, r5) ← decodeBytes r4
  some ({ evId := ei, targetId := ti, pred := pr, witness := wt, reason := rs }, r5)

theorem decodeCounterexample_append (ce : CounterexampleCode) (hce : ValidCounterexample ce) (rest : Bits) :
    decodeCounterexample (encodeCounterexample ce ++ rest) = some (ce, rest) := by
  rcases hce with ⟨h1, h2, h3, h4, h5⟩
  simp only [encodeCounterexample, decodeCounterexample, List.append_assoc]
  rw [decodeBytes_append ce.evId h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append ce.targetId h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append ce.pred h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append ce.witness h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append ce.reason h5]

structure ProvenanceCode where
  kind    : ByteList
  artId   : Nat
  origin  : ByteList
  srcEv   : ByteList
  parents : ByteList
  deriving DecidableEq, Repr

def ValidProvenance (pr : ProvenanceCode) : Prop :=
  ValidBytes pr.kind ∧ ValidBytes pr.origin ∧ ValidBytes pr.srcEv ∧ ValidBytes pr.parents

def encodeProvenance (pr : ProvenanceCode) : Bits :=
  encodeBytes pr.kind ++ encodeNat0 pr.artId ++ encodeBytes pr.origin ++
  encodeBytes pr.srcEv ++ encodeBytes pr.parents

def decodeProvenance (bs : Bits) : Option (ProvenanceCode × Bits) := do
  let (kd, r1) ← decodeBytes bs
  let (ai, r2) ← decodeNat0 r1
  let (og, r3) ← decodeBytes r2
  let (se, r4) ← decodeBytes r3
  let (pa, r5) ← decodeBytes r4
  some ({ kind := kd, artId := ai, origin := og, srcEv := se, parents := pa }, r5)

theorem decodeProvenance_append (pr : ProvenanceCode) (hpr : ValidProvenance pr) (rest : Bits) :
    decodeProvenance (encodeProvenance pr ++ rest) = some (pr, rest) := by
  rcases hpr with ⟨h1, h2, h3, h4⟩
  simp only [encodeProvenance, decodeProvenance, List.append_assoc]
  rw [decodeBytes_append pr.kind h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append pr.artId]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append pr.origin h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append pr.srcEv h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append pr.parents h4]

structure BudgetEntryCode where
  seqNo      : Nat
  evId       : ByteList
  epoch      : Nat
  stage      : ByteList
  cands64    : Nat
  ticks64    : Nat
  leanChecks : Nat
  mdlPre64   : Nat
  mdlPost64  : Nat
  deriving DecidableEq, Repr

def ValidBudgetEntry (bl : BudgetEntryCode) : Prop :=
  ValidBytes bl.evId ∧ ValidBytes bl.stage ∧ ValidU64 bl.cands64 ∧ ValidU64 bl.ticks64 ∧
  ValidU64 bl.mdlPre64 ∧ ValidU64 bl.mdlPost64

def encodeBudgetEntry (bl : BudgetEntryCode) : Bits :=
  encodeNat0 bl.seqNo ++ encodeBytes bl.evId ++ encodeNat0 bl.epoch ++ encodeBytes bl.stage ++
  encodeUint 64 bl.cands64 ++ encodeUint 64 bl.ticks64 ++ encodeNat0 bl.leanChecks ++
  encodeUint 64 bl.mdlPre64 ++ encodeUint 64 bl.mdlPost64

def decodeBudgetEntry (bs : Bits) : Option (BudgetEntryCode × Bits) := do
  let (sn, r1) ← decodeNat0 bs
  let (ev, r2) ← decodeBytes r1
  let (ep, r3) ← decodeNat0 r2
  let (sg, r4) ← decodeBytes r3
  let (cd, r5) ← decodeUint 64 r4
  let (tk, r6) ← decodeUint 64 r5
  let (lc, r7) ← decodeNat0 r6
  let (m1, r8) ← decodeUint 64 r7
  let (m2, r9) ← decodeUint 64 r8
  some ({ seqNo := sn, evId := ev, epoch := ep, stage := sg, cands64 := cd, ticks64 := tk,
          leanChecks := lc, mdlPre64 := m1, mdlPost64 := m2 }, r9)

theorem decodeBudgetEntry_append (bl : BudgetEntryCode) (hbl : ValidBudgetEntry bl) (rest : Bits) :
    decodeBudgetEntry (encodeBudgetEntry bl ++ rest) = some (bl, rest) := by
  rcases hbl with ⟨h1, h2, h3, h4, h5, h6⟩
  simp only [encodeBudgetEntry, decodeBudgetEntry, List.append_assoc]
  rw [decodeNat0_encodeNat0_append bl.seqNo]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append bl.evId h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append bl.epoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append bl.stage h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 bl.cands64 h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 bl.ticks64 h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append bl.leanChecks]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 bl.mdlPre64 h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 bl.mdlPost64 h6]

structure NegTransferCode where
  evId        : ByteList
  epoch       : Nat
  candId      : ByteList
  probeId     : ByteList
  expVal      : Int
  obsVal      : Int
  ticksPre64  : Nat
  ticksPost64 : Nat
  action      : ByteList
  deriving DecidableEq, Repr

def ValidNegTransfer (nt : NegTransferCode) : Prop :=
  ValidBytes nt.evId ∧ ValidBytes nt.candId ∧ ValidBytes nt.probeId ∧
  ValidU64 nt.ticksPre64 ∧ ValidU64 nt.ticksPost64 ∧ ValidBytes nt.action

def encodeNegTransfer (nt : NegTransferCode) : Bits :=
  encodeBytes nt.evId ++ encodeNat0 nt.epoch ++ encodeBytes nt.candId ++ encodeBytes nt.probeId ++
  encodeInt nt.expVal ++ encodeInt nt.obsVal ++ encodeUint 64 nt.ticksPre64 ++
  encodeUint 64 nt.ticksPost64 ++ encodeBytes nt.action

def decodeNegTransfer (bs : Bits) : Option (NegTransferCode × Bits) := do
  let (ev, r1) ← decodeBytes bs
  let (ep, r2) ← decodeNat0 r1
  let (cd, r3) ← decodeBytes r2
  let (pb, r4) ← decodeBytes r3
  let (ex, r5) ← decodeInt r4
  let (ob, r6) ← decodeInt r5
  let (t1, r7) ← decodeUint 64 r6
  let (t2, r8) ← decodeUint 64 r7
  let (ac, r9) ← decodeBytes r8
  some ({ evId := ev, epoch := ep, candId := cd, probeId := pb, expVal := ex, obsVal := ob,
          ticksPre64 := t1, ticksPost64 := t2, action := ac }, r9)

theorem decodeNegTransfer_append (nt : NegTransferCode) (hnt : ValidNegTransfer nt) (rest : Bits) :
    decodeNegTransfer (encodeNegTransfer nt ++ rest) = some (nt, rest) := by
  rcases hnt with ⟨h1, h2, h3, h4, h5, h6⟩
  simp only [encodeNegTransfer, decodeNegTransfer, List.append_assoc]
  rw [decodeBytes_append nt.evId h1]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append nt.epoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append nt.candId h2]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append nt.probeId h3]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append nt.expVal]; dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append nt.obsVal]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 nt.ticksPre64 h4]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 nt.ticksPost64 h5]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append nt.action h6]

structure FullOrganomeCode where
  constitutionSha  : ByteList
  epoch            : Nat
  stageName        : ByteList
  rngState64       : Nat
  organs           : List OrganFullCode
  proofCerts       : List ProofCertCode
  lineage          : List LineageCode
  statusIndex      : List StatusFullCode
  routingTable     : List RouteFullCode
  laws             : List LawFullCode
  learner          : LearnerFullCode
  algebras         : List AlgebraCode
  quotients        : List QuotientCode
  counterexamples  : List CounterexampleCode
  provenance       : List ProvenanceCode
  budgetLedger     : List BudgetEntryCode
  negativeTransfer : List NegTransferCode
  deriving DecidableEq, Repr

def ValidFullOrganome (g : FullOrganomeCode) : Prop :=
  ValidBytes g.constitutionSha ∧ ValidBytes g.stageName ∧ ValidU64 g.rngState64 ∧
  (∀ o ∈ g.organs, ValidOrganFull o) ∧
  (∀ c ∈ g.proofCerts, ValidProofCert c) ∧
  (∀ l ∈ g.lineage, ValidLineage l) ∧
  (∀ s ∈ g.statusIndex, ValidStatusFull s) ∧
  (∀ rt ∈ g.routingTable, ValidRouteFull rt) ∧
  (∀ w ∈ g.laws, ValidLawFull w) ∧
  ValidLearnerFull g.learner ∧
  (∀ a ∈ g.algebras, ValidAlgebra a) ∧
  (∀ q ∈ g.quotients, ValidQuotient q) ∧
  (∀ ce ∈ g.counterexamples, ValidCounterexample ce) ∧
  (∀ pr ∈ g.provenance, ValidProvenance pr) ∧
  (∀ bl ∈ g.budgetLedger, ValidBudgetEntry bl) ∧
  (∀ nt ∈ g.negativeTransfer, ValidNegTransfer nt)

def encodeFullOrganome (g : FullOrganomeCode) : Bits :=
  encodeBytes g.constitutionSha ++ encodeNat0 g.epoch ++ encodeBytes g.stageName ++ encodeUint 64 g.rngState64 ++
  encodeList encodeOrganFull g.organs ++ encodeList encodeProofCert g.proofCerts ++
  encodeList encodeLineage g.lineage ++ encodeList encodeStatusFull g.statusIndex ++
  encodeList encodeRouteFull g.routingTable ++ encodeList encodeLawFull g.laws ++
  encodeLearnerFull g.learner ++ encodeList encodeAlgebra g.algebras ++
  encodeList encodeQuotient g.quotients ++ encodeList encodeCounterexample g.counterexamples ++
  encodeList encodeProvenance g.provenance ++ encodeList encodeBudgetEntry g.budgetLedger ++
  encodeList encodeNegTransfer g.negativeTransfer

def decodeFullOrganome (bs : Bits) : Option (FullOrganomeCode × Bits) := do
  let (cs, r1) ← decodeBytes bs
  let (ep, r2) ← decodeNat0 r1
  let (sn, r3) ← decodeBytes r2
  let (rg, r4) ← decodeUint 64 r3
  let (os, r5) ← decodeList decodeOrganFull r4
  let (pc, r6) ← decodeList decodeProofCert r5
  let (ln, r7) ← decodeList decodeLineage r6
  let (si, r8) ← decodeList decodeStatusFull r7
  let (rt, r9) ← decodeList decodeRouteFull r8
  let (lw, r10) ← decodeList decodeLawFull r9
  let (lr, r11) ← decodeLearnerFull r10
  let (al, r12) ← decodeList decodeAlgebra r11
  let (qt, r13) ← decodeList decodeQuotient r12
  let (ce, r14) ← decodeList decodeCounterexample r13
  let (pr, r15) ← decodeList decodeProvenance r14
  let (bl, r16) ← decodeList decodeBudgetEntry r15
  let (nt, r17) ← decodeList decodeNegTransfer r16
  some ({ constitutionSha := cs, epoch := ep, stageName := sn, rngState64 := rg,
          organs := os, proofCerts := pc, lineage := ln, statusIndex := si,
          routingTable := rt, laws := lw, learner := lr, algebras := al,
          quotients := qt, counterexamples := ce, provenance := pr,
          budgetLedger := bl, negativeTransfer := nt }, r17)

theorem decodeFullOrganome_encodeFullOrganome_append
    (g : FullOrganomeCode) (hg : ValidFullOrganome g) (rest : Bits) :
    decodeFullOrganome (encodeFullOrganome g ++ rest) = some (g, rest) := by
  rcases hg with ⟨hcs, hsn, hrg, ho, hpc, hln, hsi, hrt, hlw, hlr, hal, hqt, hce, hpr, hbl, hnt⟩
  simp only [encodeFullOrganome, decodeFullOrganome, List.append_assoc]
  rw [decodeBytes_append g.constitutionSha hcs]; dsimp only [Bind.bind, Option.bind]
  rw [decodeNat0_encodeNat0_append g.epoch]; dsimp only [Bind.bind, Option.bind]
  rw [decodeBytes_append g.stageName hsn]; dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 g.rngState64 hrg]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeOrganFull_append g.organs ho]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeProofCert_append g.proofCerts hpc]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeLineage_append g.lineage hln]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeStatusFull_append g.statusIndex hsi]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeRouteFull_append g.routingTable hrt]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeLawFull_append g.laws hlw]; dsimp only [Bind.bind, Option.bind]
  rw [decodeLearnerFull_append g.learner hlr]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeAlgebra_append g.algebras hal]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeQuotient_append g.quotients hqt]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeCounterexample_append g.counterexamples hce]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeProvenance_append g.provenance hpr]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeBudgetEntry_append g.budgetLedger hbl]; dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeNegTransfer_append g.negativeTransfer hnt]

theorem full_organome_code_prefix_free
    (g1 g2 : FullOrganomeCode) (hg1 : ValidFullOrganome g1) (hg2 : ValidFullOrganome g2)
    (t1 t2 : Bits) (heq : encodeFullOrganome g1 ++ t1 = encodeFullOrganome g2 ++ t2) :
    g1 = g2 ∧ t1 = t2 := by
  have d1 := decodeFullOrganome_encodeFullOrganome_append g1 hg1 t1
  have d2 := decodeFullOrganome_encodeFullOrganome_append g2 hg2 t2
  rw [heq] at d1
  rw [d1] at d2
  injection d2 with hpair
  injection hpair with hgs hts
  exact ⟨hgs, hts⟩

def s00InitialFullExample : FullOrganomeCode :=
  { constitutionSha := [], epoch := 0, stageName := [], rngState64 := 0,
    organs := [], proofCerts := [], lineage := [], statusIndex := [],
    routingTable := [], laws := [],
    learner := { innateFlags4 := 15, organs := [], edges := [], seed64 := 1, state64 := 1,
                 cursor := 0, evalCount64 := 0, explored := [], pending := [],
                 stageId := 0, guidanceFlag := 0,
                 opWeights := [10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10] },
    algebras := [], quotients := [], counterexamples := [], provenance := [],
    budgetLedger := [], negativeTransfer := [] }

theorem s00InitialFullExample_valid : ValidFullOrganome s00InitialFullExample := by
  simp [ValidFullOrganome, ValidLearnerFull, ValidBytes, ValidU64, s00InitialFullExample]

#print axioms decodeFullOrganome_encodeFullOrganome_append
#print axioms full_organome_code_prefix_free
#print axioms s00InitialFullExample_valid

end FNKraftCodec
