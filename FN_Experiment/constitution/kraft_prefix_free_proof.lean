/-
  FN-v2.3-Final Exact Prefix-Free Kraft Codec & Remaining-Bitstream Proof
  Bare Lean 4.36.0: 0 `import`, 0 `sorry`, `-DwarningAsError=true`.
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
    simp only [Bind.bind, Option.bind]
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

def ValidAstNode (n : AstNodeCode) : Prop :=
  n.op < 16 ∧ n.aux < 256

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
  rw [decodeUint_encodeUint_append 4 n.op hop]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 8 n.aux haux]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.organId]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.litVal]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c0]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c1]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append n.c2]
  dsimp only [Bind.bind, Option.bind]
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
  rw [decodeList_append decodeAstNode_append p.nodes hns]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append p.root]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 p.paramArgc hpa]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 3 p.returnArity hra]

structure OrganPayloadCode where
  id  : Nat
  ast : AstProgCode
  deriving DecidableEq, Repr

def ValidOrganPayload (o : OrganPayloadCode) : Prop := ValidAstProg o.ast

def encodeOrganPayload (o : OrganPayloadCode) : Bits :=
  encodeNat0 o.id ++ encodeAstProg o.ast

def decodeOrganPayload (bs : Bits) : Option (OrganPayloadCode × Bits) := do
  let (oid, r1) ← decodeNat0 bs
  let (ast, r2) ← decodeAstProg r1
  some ({ id := oid, ast := ast }, r2)

theorem decodeOrganPayload_append (o : OrganPayloadCode) (ho : ValidOrganPayload o) (rest : Bits) :
    decodeOrganPayload (encodeOrganPayload o ++ rest) = some (o, rest) := by
  simp only [encodeOrganPayload, decodeOrganPayload, List.append_assoc]
  rw [decodeNat0_encodeNat0_append o.id]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append o.ast ho]

structure StatusCode where
  organId      : Nat
  state        : Nat
  supersededBy : Int
  deriving DecidableEq, Repr

def ValidStatus (s : StatusCode) : Prop := s.state < 4

def encodeStatus (s : StatusCode) : Bits :=
  encodeNat0 s.organId ++ encodeUint 2 s.state ++ encodeInt s.supersededBy

def decodeStatus (bs : Bits) : Option (StatusCode × Bits) := do
  let (oid, r1) ← decodeNat0 bs
  let (st, r2) ← decodeUint 2 r1
  let (sb, r3) ← decodeInt r2
  some ({ organId := oid, state := st, supersededBy := sb }, r3)

theorem decodeStatus_append (s : StatusCode) (hs : ValidStatus s) (rest : Bits) :
    decodeStatus (encodeStatus s ++ rest) = some (s, rest) := by
  simp only [encodeStatus, decodeStatus, List.append_assoc]
  rw [decodeNat0_encodeNat0_append s.organId]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 s.state hs]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append s.supersededBy]

structure LawCode where
  id       : Nat
  active   : Nat
  numHoles : Nat
  guard    : AstProgCode
  pattern  : AstProgCode
  repl     : AstProgCode
  deriving DecidableEq, Repr

def ValidLaw (l : LawCode) : Prop :=
  l.active < 2 ∧ l.numHoles < 16 ∧ ValidAstProg l.guard ∧ ValidAstProg l.pattern ∧ ValidAstProg l.repl

def encodeLaw (l : LawCode) : Bits :=
  encodeNat0 l.id ++ encodeUint 1 l.active ++ encodeUint 4 l.numHoles ++
  encodeAstProg l.guard ++ encodeAstProg l.pattern ++ encodeAstProg l.repl

def decodeLaw (bs : Bits) : Option (LawCode × Bits) := do
  let (lid, r1) ← decodeNat0 bs
  let (act, r2) ← decodeUint 1 r1
  let (nh, r3) ← decodeUint 4 r2
  let (gd, r4) ← decodeAstProg r3
  let (pt, r5) ← decodeAstProg r4
  let (rp, r6) ← decodeAstProg r5
  some ({ id := lid, active := act, numHoles := nh, guard := gd, pattern := pt, repl := rp }, r6)

theorem decodeLaw_append (l : LawCode) (hl : ValidLaw l) (rest : Bits) :
    decodeLaw (encodeLaw l ++ rest) = some (l, rest) := by
  rcases hl with ⟨hact, hnh, hgd, hpt, hrp⟩
  simp only [encodeLaw, decodeLaw, List.append_assoc]
  rw [decodeNat0_encodeNat0_append l.id]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 1 l.active hact]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 l.numHoles hnh]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append l.guard hgd]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append l.pattern hpt]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeAstProg_append l.repl hrp]

structure CanonicalGenome where
  organs        : List OrganPayloadCode
  statusIndex   : List StatusCode
  routingTable  : List (Nat × Int)
  laws          : List LawCode
  learnerStage  : Nat
  probeMask     : Nat
  deriving DecidableEq, Repr

def ValidGenome (g : CanonicalGenome) : Prop :=
  (∀ o ∈ g.organs, ValidOrganPayload o) ∧
  (∀ s ∈ g.statusIndex, ValidStatus s) ∧
  (∀ l ∈ g.laws, ValidLaw l) ∧
  g.learnerStage < 16 ∧ g.probeMask < 64

def encodeRoute (rt : Nat × Int) : Bits := encodeNat0 rt.1 ++ encodeInt rt.2
def decodeRoute (bs : Bits) : Option ((Nat × Int) × Bits) := do
  let (a, r1) ← decodeNat0 bs
  let (b, r2) ← decodeInt r1
  some ((a, b), r2)

theorem decodeRoute_append (rt : Nat × Int) (rest : Bits) :
    decodeRoute (encodeRoute rt ++ rest) = some (rt, rest) := by
  simp only [encodeRoute, decodeRoute, List.append_assoc]
  rw [decodeNat0_encodeNat0_append rt.1]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeInt_encodeInt_append rt.2]

def encodeGenome (g : CanonicalGenome) : Bits :=
  encodeList encodeOrganPayload g.organs ++
  encodeList encodeStatus g.statusIndex ++
  encodeList encodeRoute g.routingTable ++
  encodeList encodeLaw g.laws ++
  encodeUint 4 g.learnerStage ++
  encodeUint 6 g.probeMask

def decodeGenome (bs : Bits) : Option (CanonicalGenome × Bits) := do
  let (os, r1) ← decodeList decodeOrganPayload bs
  let (ss, r2) ← decodeList decodeStatus r1
  let (rs, r3) ← decodeList decodeRoute r2
  let (ls, r4) ← decodeList decodeLaw r3
  let (stg, r5) ← decodeUint 4 r4
  let (pm, r6) ← decodeUint 6 r5
  some ({ organs := os, statusIndex := ss, routingTable := rs, laws := ls,
          learnerStage := stg, probeMask := pm }, r6)

theorem decodeGenome_encodeGenome_append
    (g : CanonicalGenome) (hg : ValidGenome g) (rest : Bits) :
    decodeGenome (encodeGenome g ++ rest) = some (g, rest) := by
  rcases hg with ⟨ho, hs, hl, hstg, hpm⟩
  simp only [encodeGenome, decodeGenome, List.append_assoc]
  rw [decodeList_append decodeOrganPayload_append g.organs ho]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeStatus_append g.statusIndex hs]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append (fun rt _ r => decodeRoute_append rt r) g.routingTable (fun _ _ => trivial)]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeList_append decodeLaw_append g.laws hl]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 4 g.learnerStage hstg]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 6 g.probeMask hpm]

theorem genome_code_prefix_free
    (g1 g2 : CanonicalGenome) (hg1 : ValidGenome g1) (hg2 : ValidGenome g2)
    (t1 t2 : Bits) (heq : encodeGenome g1 ++ t1 = encodeGenome g2 ++ t2) :
    g1 = g2 ∧ t1 = t2 := by
  have d1 := decodeGenome_encodeGenome_append g1 hg1 t1
  have d2 := decodeGenome_encodeGenome_append g2 hg2 t2
  rw [heq] at d1
  rw [d1] at d2
  injection d2 with hpair
  injection hpair with hgs hts
  exact ⟨hgs, hts⟩

def s00InitialExample : CanonicalGenome :=
  { organs := [], statusIndex := [], routingTable := [], laws := [],
    learnerStage := 0, probeMask := 0 }

theorem s00InitialExample_valid : ValidGenome s00InitialExample := by
  simp [ValidGenome, s00InitialExample]

#print axioms decodeGenome_encodeGenome_append
#print axioms genome_code_prefix_free
#print axioms s00InitialExample_valid

end FNKraftCodec
