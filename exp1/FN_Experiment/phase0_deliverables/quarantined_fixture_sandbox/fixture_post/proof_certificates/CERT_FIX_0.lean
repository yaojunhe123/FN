theorem o0_n0 : getNode? decodedOrgan_0.nodes 0 = some { op := .lit, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n1 : getNode? decodedOrgan_0.nodes 1 = some { op := .lit, aux := 0, organId := -1, litVal := 1, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n2 : getNode? decodedOrgan_0.nodes 2 = some { op := .var, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n3 : getNode? decodedOrgan_0.nodes 3 = some { op := .var, aux := 2, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n4 : getNode? decodedOrgan_0.nodes 4 = some { op := .var, aux := 3, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o0_n5 : getNode? decodedOrgan_0.nodes 5 = some { op := .alu2, aux := 0, organId := -1, litVal := 0, c0 := 4, c1 := 3, c2 := -1, c3 := -1 } := by decide
theorem o0_n6 : getNode? decodedOrgan_0.nodes 6 = some { op := .forRange, aux := 2, organId := -1, litVal := 0, c0 := 1, c1 := 2, c2 := 0, c3 := 5 } := by decide

theorem o0_slot0 (x n : Int) : getSlot (bindArgs [Value.scalar x] n) 0 = Value.scalar x := rfl
theorem o0_slot2 (x n i s : Int) : getSlot (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar i)) (2 + 1) (Value.scalar s)) 2 = Value.scalar i := rfl
theorem o0_slot3 (x n i s : Int) : getSlot (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar i)) (2 + 1) (Value.scalar s)) 3 = Value.scalar s := rfl

def o0Step (e : Slots16) (tk : Nat) : Except ExecStatus (Value × Nat) :=
  evalNode [] [] true 100000 0 decodedOrgan_0 5 e tk 7

theorem o0Step_eq (x n : Int) (done : Nat) (hdom : done < 10000) :
    o0Step (setSlot (setSlot (bindArgs [Value.scalar x] n) 2 (Value.scalar ((done : Int) + 1))) (2 + 1) (Value.scalar (indepSumRec done))) ((4 + 4 * done) + 1) =
      .ok (Value.scalar (indepSumRec (done + 1)), 4 + 4 * (done + 1)) := by
  have hb1 : ¬ (100000 ≤ (4 + 4 * done) + 1) := by omega
  have hb2 : ¬ (100000 ≤ ((4 + 4 * done) + 1) + 1) := by omega
  have hb3 : ¬ (100000 ≤ (((4 + 4 * done) + 1) + 1) + 1) := by omega
  have hv2 : 2 < 16 := by decide
  have hv3 : 3 < 16 := by decide
  have hs128 := indepSumRec_inI128 (done + 1) (by omega)
  have hadd_step : checkedAdd (indepSumRec done) ((done : Int) + 1) = .ok (indepSumRec (done + 1)) := by
    unfold checkedAdd
    have heq : indepSumRec done + ((done : Int) + 1) = indepSumRec (done + 1) := rfl
    rw [heq]; simp only [hs128, ↓reduceIte]
  have htk : (((4 + 4 * done) + 1) + 1) + 1 + 1 = 4 + 4 * (done + 1) := by omega
  unfold o0Step
  simp only [evalNode, o0_n5, o0_n4, o0_n3, o0_slot3, o0_slot2, scalar_lane0,
    hb1, hb2, hb3, hv2, hv3, aluOfNat, evalAlu2_add, Bind.bind, Except.bind, ↓reduceIte,
    hadd_step, htk]

theorem organ0_loop_invariant (x n : Int) (rem done : Nat) (hdom : done + rem ≤ 10000) :
    runForLoop o0Step 2 (bindArgs [Value.scalar x] n) 100000 rem ((done : Int) + 1)
      (Value.scalar (indepSumRec done)) (4 + 4 * done) =
      .ok (Value.scalar (indepSumRec (done + rem)), 4 + 4 * (done + rem)) := by
  induction rem generalizing done with
  | zero =>
    have hz : done + 0 = done := Nat.add_zero done
    rw [hz]; rfl
  | succ m ih =>
    have hb0 : ¬ (100000 ≤ 4 + 4 * done) := by omega
    have hstep := o0Step_eq x n done (by omega)
    have hcur : ((done : Int) + 1) + 1 = ((done + 1 : Nat) : Int) + 1 := by omega
    have hadj : (done + 1) + m = done + (m + 1) := by omega
    rw [runForLoop]
    simp only [hb0, ↓reduceIte, Bind.bind, Except.bind, hstep, hcur]
    rw [ih (done + 1) (by omega), hadj]

theorem o0_child1 (env : Slots16) :
    evalNode [] [] true 100000 0 decodedOrgan_0 1 env 1 7 = .ok (Value.scalar 1, 2) := by
  have hb : ¬ (100000 ≤ 1) := by decide
  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, o0_n1]

theorem o0_child2 (x n : Int) :
    evalNode [] [] true 100000 0 decodedOrgan_0 2 (bindArgs [Value.scalar x] n) 2 7 = .ok (Value.scalar x, 3) := by
  have hb : ¬ (100000 ≤ 2) := by decide
  have hv : 0 < 16 := by decide
  rw [evalNode.eq_2]; simp only [hb, hv, ↓reduceIte, o0_n2, o0_slot0]

theorem o0_child0 (env : Slots16) :
    evalNode [] [] true 100000 0 decodedOrgan_0 0 env 3 7 = .ok (Value.scalar 0, 4) := by
  have hb : ¬ (100000 ≤ 3) := by decide
  rw [evalNode.eq_2]; simp only [hb, ↓reduceIte, o0_n0]

theorem o0_root6 (k : Nat) (n : Int) (hk0 : k ≠ 0) (hk : k ≤ 10000) :
    evalNode [] [] true 100000 0 decodedOrgan_0 6 (bindArgs [Value.scalar (k : Int)] n) 0 8 =
      .ok (Value.scalar (indepSumRec k), 4 + 4 * k) := by
  have hb0 : ¬ (100000 ≤ 0) := by decide
  have hv15 : ¬ (15 ≤ 2) := by decide
  have hge1 : ¬ ((k : Int) < 1) := by omega
  have hcnt : ((k : Int) - 1 + 1).toNat = k := by omega
  have hc1 := o0_child1 (bindArgs [Value.scalar (k : Int)] n)
  have hc2 := o0_child2 (k : Int) n
  have hc0 := o0_child0 (bindArgs [Value.scalar (k : Int)] n)
  have hinv := organ0_loop_invariant (k : Int) n k 0 (by omega)
  have h0z : ((0 : Nat) : Int) + 1 = 1 := rfl
  have h0s : indepSumRec 0 = 0 := rfl
  have h0t : 4 + 4 * 0 = 4 := rfl
  have h0a : 0 + k = k := Nat.zero_add k
  rw [h0z, h0s, h0t, h0a] at hinv
  rw [evalNode.eq_2]
  simp only [Nat.reduceAdd, hb0, hv15, ↓reduceIte, o0_n6, hc1, hc2, hc0, Bind.bind, Except.bind, scalar_lane0, hge1, hcnt]
  exact hinv

theorem organ0_universal_domain_proof (k : Nat) (hk : k ≤ 10000) :
    evalProgram decodedOrgan_0 [(k : Int)] [] [] 100000 8 true = .ok (Value.scalar (indepSumRec k)) := by
  by_cases hk0 : k = 0
  · subst hk0; decide
  · have hr6 := o0_root6 k (Int.ofNat 0) hk0 hk
    have hsafe := indepSumRec_inSafeI64 k (by omega)
    have hroot : decodedOrgan_0.root = 6 := rfl
    have har : (decodedOrgan_0.returnArity = 1) = True := by decide
    unfold evalProgram
    simp only [List.take, List.map, List.length, hroot, har, hr6, Bind.bind, Except.bind, scalar_lane0, hsafe, ↓reduceIte]
