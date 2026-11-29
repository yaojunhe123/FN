/-
  FN-Exp4 Single-Cell Epistemic State & Transition Invariants
  Bare Lean 4.36.0 `Init` (`0` `import` lines, `0` `sorry`, `-DwarningAsError=true`).

  Machine-checks the four foundational single-cell safety obligations:
    1. `unknown_obligation_not_fixed_point`: Non-empty unsatisfied obligations `U_t ≠ []`
       (including every `Unknown` prediction) strictly refute `isLocalFixedPoint`.
    2. `provisional_chaos_bucket_not_formal_quotient`: The initial undifferentiated bucket
       `pi_0(x) = 0` carries `ProvisionalUndifferentiated` status and cannot mint a proved
       mathematical quotient certificate.
    3. `step_preserves_prefix_history_monotone_work_and_hist_neg`: Across all single-cell
       transitions (match, unknown, mismatch, commit, timeout rollback), `H_t` is a prefix
       of `H_{t+1}`, cumulative work `W_t ≤ W_{t+1}`, `historicalNegPole` never decreases,
       and timeout rollback restores `G_t` identically with `0` negative-pole increment.
    4. `lineage_observer_semantic_transparency`: Enabling vs disabling passive lineage taint
       tracking yields an identical logical cell state `(P, G, Q, H, W_alg, U)` at every step.
-/

namespace FNExp4SingleCellInvariants

inductive QuotientTag where
  | ProvisionalUndifferentiated : QuotientTag
  | ProvisionalPointSplit       : QuotientTag
  | FormalCertifiedQuotient     : QuotientTag
  deriving DecidableEq, Repr

structure QuotientState where
  tag      : QuotientTag
  bucketCt : Nat
  deriving DecidableEq, Repr

def initialChaosQuotient : QuotientState :=
  { tag := QuotientTag.ProvisionalUndifferentiated, bucketCt := 1 }

def canMintFormalQuotientCert (q : QuotientState) : Bool :=
  match q.tag with
  | QuotientTag.FormalCertifiedQuotient => true
  | _                                   => false

theorem provisional_chaos_bucket_not_formal_quotient :
    canMintFormalQuotientCert initialChaosQuotient = false := rfl

inductive Obligation where
  | UnknownAt (x : Int)        : Obligation
  | MismatchAt (x : Int)       : Obligation
  | CollisionAt (x : Int)      : Obligation
  deriving DecidableEq, Repr

inductive HistEvent where
  | MatchEv (ticks : Nat)      : HistEvent
  | UnknownEv (ticks : Nat)    : HistEvent
  | MismatchEv (ticks : Nat)   : HistEvent
  | CommitEv (oid ticks : Nat) : HistEvent
  | TimeoutEv (ticks : Nat)    : HistEvent
  deriving DecidableEq, Repr

structure LogicalCellState where
  episodesP         : List (Int × Int)
  structuresG       : List Nat
  quotientQ         : QuotientState
  historyH          : List HistEvent
  workTicksW        : Nat
  obligationsU      : List Obligation
  activeNegPole     : Nat
  historicalNegPole : Nat
  deriving DecidableEq, Repr

def isLocalFixedPoint (tensionCap : Nat) (st : LogicalCellState) : Bool :=
  st.obligationsU.isEmpty &&
  decide (st.activeNegPole = 0) &&
  decide (st.quotientQ.bucketCt ≤ tensionCap)

/-- Constraint 1: Any state carrying an unsatisfied obligation (such as after returning
    `Unknown`) is NEVER classified as a local fixed point. -/
theorem unknown_obligation_not_fixed_point
    (tensionCap : Nat) (st : LogicalCellState) (x : Int)
    (hU : st.obligationsU = Obligation.UnknownAt x :: tl) :
    isLocalFixedPoint tensionCap st = false := by
  simp [isLocalFixedPoint, hU]

theorem nonempty_obligations_not_fixed_point
    (tensionCap : Nat) (st : LogicalCellState)
    (hne : st.obligationsU ≠ []) :
    isLocalFixedPoint tensionCap st = false := by
  cases h : st.obligationsU with
  | nil => contradiction
  | cons hd tl => simp [isLocalFixedPoint, h]

inductive StepTransition where
  | MatchStep (ticks : Nat)
  | UnknownStep (x : Int) (ticks : Nat)
  | MismatchStep (x : Int) (ticks : Nat)
  | CommitStep (newOrganId : Nat) (ticks : Nat)
  | TimeoutRollbackStep (speculativeOrgans : List Nat) (ticks : Nat)
  deriving DecidableEq, Repr

def applyLogicalTransition (st : LogicalCellState) (tr : StepTransition) : LogicalCellState :=
  match tr with
  | StepTransition.MatchStep k =>
      { st with
        historyH := st.historyH ++ [HistEvent.MatchEv k],
        workTicksW := st.workTicksW + k }
  | StepTransition.UnknownStep x k =>
      { st with
        historyH := st.historyH ++ [HistEvent.UnknownEv k],
        workTicksW := st.workTicksW + k,
        obligationsU := st.obligationsU ++ [Obligation.UnknownAt x] }
  | StepTransition.MismatchStep x k =>
      { st with
        historyH := st.historyH ++ [HistEvent.MismatchEv k],
        workTicksW := st.workTicksW + k,
        obligationsU := st.obligationsU ++ [Obligation.MismatchAt x],
        activeNegPole := st.activeNegPole + 1,
        historicalNegPole := st.historicalNegPole + 1 }
  | StepTransition.CommitStep oid k =>
      { st with
        structuresG := st.structuresG ++ [oid],
        historyH := st.historyH ++ [HistEvent.CommitEv oid k],
        workTicksW := st.workTicksW + k,
        obligationsU := [],
        activeNegPole := 0 }
  | StepTransition.TimeoutRollbackStep _specG k =>
      -- Speculative structures `_specG` are discarded (`structuresG := st.structuresG`),
      -- while spent work `k` and timeout history are retained with 0 negative-pole increment!
      { st with
        structuresG := st.structuresG,
        historyH := st.historyH ++ [HistEvent.TimeoutEv k],
        workTicksW := st.workTicksW + k }

theorem prefix_append_single {α : Type} (xs : List α) (e : α) :
    List.IsPrefix xs (xs ++ [e]) :=
  ⟨[e], rfl⟩

/-- Constraint 1 & Rollback Invariant: Every single-cell transition preserves `H_t` as an
    exact prefix of `H_{t+1}`, never decreases `workTicksW`, and never erases `historicalNegPole`
    (even when `CommitStep` clears `activeNegPole` to `0`). On `TimeoutRollbackStep`, `structuresG`
    and both negative poles remain unchanged. -/
theorem step_preserves_prefix_history_monotone_work_and_hist_neg
    (st : LogicalCellState) (tr : StepTransition) :
    let st' := applyLogicalTransition st tr
    List.IsPrefix st.historyH st'.historyH ∧
    st.workTicksW ≤ st'.workTicksW ∧
    st.historicalNegPole ≤ st'.historicalNegPole ∧
    (∀ specG k, tr = StepTransition.TimeoutRollbackStep specG k →
      st'.structuresG = st.structuresG ∧
      st'.activeNegPole = st.activeNegPole ∧
      st'.historicalNegPole = st.historicalNegPole) := by
  cases tr with
  | MatchStep k =>
      dsimp [applyLogicalTransition]
      refine ⟨prefix_append_single _ _, by omega, by omega, ?_⟩
      intro _ _ h; cases h
  | UnknownStep x k =>
      dsimp [applyLogicalTransition]
      refine ⟨prefix_append_single _ _, by omega, by omega, ?_⟩
      intro _ _ h; cases h
  | MismatchStep x k =>
      dsimp [applyLogicalTransition]
      refine ⟨prefix_append_single _ _, by omega, by omega, ?_⟩
      intro _ _ h; cases h
  | CommitStep oid k =>
      dsimp [applyLogicalTransition]
      refine ⟨prefix_append_single _ _, by omega, by omega, ?_⟩
      intro _ _ h; cases h
  | TimeoutRollbackStep sg k =>
      dsimp [applyLogicalTransition]
      refine ⟨prefix_append_single _ _, by omega, by omega, ?_⟩
      intro _ _ h
      exact ⟨rfl, rfl, rfl⟩

/-- Semantic Transparency of Lineage Observation Shell:
    Full runtime state pairs `LogicalCellState` with an optional passive `ObserverShadow`.
    Stepping with `trackLineage = true` vs `trackLineage = false` produces the exact same
    `LogicalCellState` across any finite sequence of transitions. -/
structure ObservedCellState where
  logical     : LogicalCellState
  taintShadow : List Nat
  obsCpuNs    : Nat
  deriving DecidableEq, Repr

def stepObserved
    (ost : ObservedCellState)
    (tr : StepTransition)
    (trackLineage : Bool)
    (newTaint : List Nat)
    (measuredObsNs : Nat) : ObservedCellState :=
  { logical     := applyLogicalTransition ost.logical tr,
    taintShadow := if trackLineage then ost.taintShadow ++ newTaint else [],
    obsCpuNs    := if trackLineage then ost.obsCpuNs + measuredObsNs else 0 }

def runObservedTrace
    : ObservedCellState → List (StepTransition × List Nat × Nat) → Bool → ObservedCellState
  | ost, [], _ => ost
  | ost, (tr, nt, ns) :: rest, flag =>
      runObservedTrace (stepObserved ost tr flag nt ns) rest flag

theorem lineage_observer_semantic_transparency
    (initLogical : LogicalCellState)
    (shOn shOff : List Nat)
    (nsOn nsOff : Nat)
    (trace : List (StepTransition × List Nat × Nat)) :
    (runObservedTrace { logical := initLogical, taintShadow := shOn, obsCpuNs := nsOn } trace true).logical =
    (runObservedTrace { logical := initLogical, taintShadow := shOff, obsCpuNs := nsOff } trace false).logical := by
  induction trace generalizing initLogical shOn shOff nsOn nsOff with
  | nil => rfl
  | cons hd tl ih =>
      rcases hd with ⟨tr, nt, ns⟩
      simp only [runObservedTrace, stepObserved]
      exact ih (applyLogicalTransition initLogical tr) (shOn ++ nt) [] (nsOn + ns) 0

/-- Constraint P0-04: Negative pole & semantic counterexample flag are bound strictly to
    concrete predictions issued by an active structure (`predictorOrganId > 0`).
    Provisional undifferentiated bucket splits (`predictorOrganId = 0`) record a classification
    split without incrementing `historicalNegPole` or minting a program semantic counterexample. -/
structure PredictionAuditEvent where
  predictorOrganId       : Nat
  semanticCounterexample : Bool
  provisionalSplit       : Bool
  negIncrement           : Nat
  deriving DecidableEq, Repr

def classifyDisagreement (predictorOrganId : Nat) : PredictionAuditEvent :=
  if predictorOrganId = 0 then
    { predictorOrganId := 0,
      semanticCounterexample := false,
      provisionalSplit := true,
      negIncrement := 0 }
  else
    { predictorOrganId := predictorOrganId,
      semanticCounterexample := true,
      provisionalSplit := false,
      negIncrement := 1 }

theorem provisional_bucket_conflict_zero_program_neg_pole :
    (classifyDisagreement 0).semanticCounterexample = false ∧
    (classifyDisagreement 0).negIncrement = 0 ∧
    (classifyDisagreement 0).provisionalSplit = true := by
  simp [classifyDisagreement]

theorem semantic_counterexample_requires_nonzero_organ (oid : Nat) :
    (classifyDisagreement oid).semanticCounterexample = true → oid > 0 := by
  cases oid with
  | zero => simp [classifyDisagreement]
  | succ n => intro _; omega

end FNExp4SingleCellInvariants
