/-
  FN-Exp4 v1.2.1 Canonical Prefix-Free Meta Kraft Codec
  Proves prefix-free unique decodability for DSL-Meta ProgObj / LearnerOrgan records.
  Bare Lean 4.36.0: 0 `import` lines, 0 `sorry`, `-DwarningAsError=true`.
-/

namespace FNExp4MetaKraftCodec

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

structure MetaNodeWire where
  op      : Nat
  subop   : Nat
  carrier : Nat
  slot    : Nat
  immLo   : Nat
  hOp     : op < 32
  hSubop  : subop < 32
  hCar    : carrier < 4
  hSlot   : slot < 32
  hImm    : immLo < 2 ^ 64

def encodeMetaNodeWire (n : MetaNodeWire) : Bits :=
  encodeUint 5 n.op ++
  encodeUint 5 n.subop ++
  encodeUint 2 n.carrier ++
  encodeUint 5 n.slot ++
  encodeUint 64 n.immLo

structure MetaNodeDecoded where
  op      : Nat
  subop   : Nat
  carrier : Nat
  slot    : Nat
  immLo   : Nat
  deriving DecidableEq

def decodeMetaNodeWire (bs : Bits) : Option (MetaNodeDecoded × Bits) := do
  let (op, r1)  ← decodeUint 5 bs
  let (sub, r2) ← decodeUint 5 r1
  let (car, r3) ← decodeUint 2 r2
  let (slt, r4) ← decodeUint 5 r3
  let (imm, r5) ← decodeUint 64 r4
  some ({ op := op, subop := sub, carrier := car, slot := slt, immLo := imm }, r5)

theorem decodeMetaNodeWire_append (n : MetaNodeWire) (rest : Bits) :
    decodeMetaNodeWire (encodeMetaNodeWire n ++ rest) =
      some ({ op := n.op, subop := n.subop, carrier := n.carrier, slot := n.slot, immLo := n.immLo }, rest) := by
  simp only [encodeMetaNodeWire, decodeMetaNodeWire, List.append_assoc]
  rw [decodeUint_encodeUint_append 5 n.op n.hOp]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 5 n.subop n.hSubop]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 2 n.carrier n.hCar]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 5 n.slot n.hSlot]
  dsimp only [Bind.bind, Option.bind]
  rw [decodeUint_encodeUint_append 64 n.immLo n.hImm]

def encodeNodePayload : List MetaNodeWire → Bits
  | []      => []
  | n :: ns => encodeMetaNodeWire n ++ encodeNodePayload ns

def encodeNodeList (ns : List MetaNodeWire) : Bits :=
  encodeUint 16 ns.length ++ encodeNodePayload ns

def decodeNodePayload : Nat → Bits → Option (List MetaNodeDecoded × Bits)
  | 0, bs     => some ([], bs)
  | k + 1, bs => do
      let (hd, r1) ← decodeMetaNodeWire bs
      let (tl, r2) ← decodeNodePayload k r1
      some (hd :: tl, r2)

def decodeNodeList (bs : Bits) : Option (List MetaNodeDecoded × Bits) := do
  let (cnt, r1) ← decodeUint 16 bs
  decodeNodePayload cnt r1

def wireToDecoded (n : MetaNodeWire) : MetaNodeDecoded :=
  { op := n.op, subop := n.subop, carrier := n.carrier, slot := n.slot, immLo := n.immLo }

theorem decodeNodePayload_append (ns : List MetaNodeWire) (rest : Bits) :
    decodeNodePayload ns.length (encodeNodePayload ns ++ rest) = some (ns.map wireToDecoded, rest) := by
  induction ns generalizing rest with
  | nil =>
    simp [encodeNodePayload, decodeNodePayload]
  | cons n tl ih =>
    simp only [List.length_cons, encodeNodePayload, List.append_assoc, decodeNodePayload]
    rw [decodeMetaNodeWire_append n]
    dsimp only [Bind.bind, Option.bind]
    rw [ih rest]
    rfl

theorem decodeNodeList_append (ns : List MetaNodeWire) (hLen : ns.length < 2 ^ 16) (rest : Bits) :
    decodeNodeList (encodeNodeList ns ++ rest) = some (ns.map wireToDecoded, rest) := by
  simp only [encodeNodeList, decodeNodeList, List.append_assoc]
  rw [decodeUint_encodeUint_append 16 ns.length hLen]
  dsimp only [Bind.bind, Option.bind]
  exact decodeNodePayload_append ns rest

theorem meta_node_list_prefix_free (ns1 ns2 : List MetaNodeWire)
    (h1 : ns1.length < 2 ^ 16) (h2 : ns2.length < 2 ^ 16) (r1 r2 : Bits)
    (h : encodeNodeList ns1 ++ r1 = encodeNodeList ns2 ++ r2) :
    ns1.map wireToDecoded = ns2.map wireToDecoded ∧ r1 = r2 := by
  have d := congrArg decodeNodeList h
  rw [decodeNodeList_append ns1 h1 r1, decodeNodeList_append ns2 h2 r2] at d
  injection d with hp
  injection hp with hns hr
  exact ⟨hns, hr⟩

#print axioms decodeNodeList_append
#print axioms meta_node_list_prefix_free

end FNExp4MetaKraftCodec
