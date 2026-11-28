theorem add1_ok (k : Nat) (hk : (k : Int) ≤ 1000000000) : checkedAdd (k : Int) 1 = .ok ((k : Int) + 1) := by
  have hmi128 : i128Min < 0 := by decide
  have hma128 : (1000000001 : Int) ≤ i128Max := by decide
  unfold checkedAdd
  have hlow : i128Min ≤ (k : Int) + 1 := by omega
  have hhigh : (k : Int) + 1 ≤ i128Max := by omega
  have hs : inI128 ((k : Int) + 1) = true := by simp [inI128, hlow, hhigh]
  simp only [hs, ↓reduceIte]

theorem mul_succ_ok (k : Nat) (hk : (k : Int) ≤ 1000000000) : checkedMul (k : Int) ((k : Int) + 1) = .ok ((k : Int) * ((k : Int) + 1)) := by
  have hmi128 : i128Min < 0 := by decide
  have hma128 : (1000000000 : Int) * 1000000001 ≤ i128Max := by decide
  have hk2 : (k : Int) + 1 ≤ 1000000001 := by omega
  have hub : (k : Int) * ((k : Int) + 1) ≤ (1000000000 : Int) * 1000000001 :=
    Int.mul_le_mul hk hk2 (by omega) (by decide)
  have hlb : 0 ≤ (k : Int) * ((k : Int) + 1) := Int.mul_nonneg (by omega) (by omega)
  unfold checkedMul
  have hlow : i128Min ≤ (k : Int) * ((k : Int) + 1) := by omega
  have hhigh : (k : Int) * ((k : Int) + 1) ≤ i128Max := by omega
  have hs : inI128 ((k : Int) * ((k : Int) + 1)) = true := by simp [inI128, hlow, hhigh]
  simp only [hs, ↓reduceIte]

theorem div2_ok (k : Nat) : checkedEdiv ((k : Int) * ((k : Int) + 1)) 2 = .ok (indepSumRec k) := by
  have hmi128 : i128Min < 0 := by decide
  have hlb : 0 ≤ (k : Int) * ((k : Int) + 1) := Int.mul_nonneg (by omega) (by omega)
  unfold checkedEdiv
  have hne : ¬ ((k : Int) * ((k : Int) + 1) = i128Min ∧ (2 : Int) = -1) := by omega
  simp only [hne, ↓reduceIte, indepSumRec_ediv_closed]

theorem o1_n0 : getNode? decodedOrgan_1.nodes 0 = some { op := .lit, aux := 0, organId := -1, litVal := 1, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o1_n1 : getNode? decodedOrgan_1.nodes 1 = some { op := .lit, aux := 0, organId := -1, litVal := 2, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o1_n2 : getNode? decodedOrgan_1.nodes 2 = some { op := .var, aux := 0, organId := -1, litVal := 0, c0 := -1, c1 := -1, c2 := -1, c3 := -1 } := by decide
theorem o1_n3 : getNode? decodedOrgan_1.nodes 3 = some { op := .alu2, aux := 0, organId := -1, litVal := 0, c0 := 2, c1 := 0, c2 := -1, c3 := -1 } := by decide
theorem o1_n4 : getNode? decodedOrgan_1.nodes 4 = some { op := .alu2, aux := 2, organId := -1, litVal := 0, c0 := 2, c1 := 3, c2 := -1, c3 := -1 } := by decide
theorem o1_n5 : getNode? decodedOrgan_1.nodes 5 = some { op := .alu2, aux := 3, organId := -1, litVal := 0, c0 := 4, c1 := 1, c2 := -1, c3 := -1 } := by decide
theorem o1_slot0 (x n : Int) : getSlot (bindArgs [Value.scalar x] n) 0 = Value.scalar x := rfl

theorem o1_ev_var (x n : Int) (tk d : Nat) (hbt : ¬ (20 ≤ tk)) :
    evalNode [] [] true 20 0 decodedOrgan_1 2 (bindArgs [Value.scalar x] n) tk (d + 1) = .ok (Value.scalar x, tk + 1) := by
  have hv0 : 0 < 16 := by decide
  rw [evalNode.eq_2]; simp only [hbt, hv0, ↓reduceIte, o1_n2, o1_slot0]

theorem o1_ev_lit0 (env : Slots16) (tk d : Nat) (hbt : ¬ (20 ≤ tk)) :
    evalNode [] [] true 20 0 decodedOrgan_1 0 env tk (d + 1) = .ok (Value.scalar 1, tk + 1) := by
  rw [evalNode.eq_2]; simp only [hbt, ↓reduceIte, o1_n0]

theorem o1_ev_lit1 (env : Slots16) (tk d : Nat) (hbt : ¬ (20 ≤ tk)) :
    evalNode [] [] true 20 0 decodedOrgan_1 1 env tk (d + 1) = .ok (Value.scalar 2, tk + 1) := by
  rw [evalNode.eq_2]; simp only [hbt, ↓reduceIte, o1_n1]

theorem o1_ev_n3 (x n : Int) (hadd : checkedAdd x 1 = .ok (x + 1)) :
    evalNode [] [] true 20 0 decodedOrgan_1 3 (bindArgs [Value.scalar x] n) 3 6 = .ok (Value.scalar (x + 1), 6) := by
  have hb3 : ¬ (20 ≤ 3) := by decide
  have hv := o1_ev_var x n 4 4 (by decide)
  have hl := o1_ev_lit0 (bindArgs [Value.scalar x] n) 5 4 (by decide)
  rw [evalNode.eq_2]
  simp only [Nat.reduceAdd, hb3, ↓reduceIte, o1_n3, aluOfNat, hv, hl, Bind.bind, Except.bind, scalar_lane0, evalAlu2_add, hadd]

theorem o1_ev_n4 (x n : Int) (hadd : checkedAdd x 1 = .ok (x + 1)) (hmul : checkedMul x (x + 1) = .ok (x * (x + 1))) :
    evalNode [] [] true 20 0 decodedOrgan_1 4 (bindArgs [Value.scalar x] n) 1 7 = .ok (Value.scalar (x * (x + 1)), 6) := by
  have hb1 : ¬ (20 ≤ 1) := by decide
  have hv := o1_ev_var x n 2 5 (by decide)
  have hn3 := o1_ev_n3 x n hadd
  rw [evalNode.eq_2]
  simp only [Nat.reduceAdd, hb1, ↓reduceIte, o1_n4, aluOfNat, hv, hn3, Bind.bind, Except.bind, scalar_lane0, evalAlu2_mul, hmul]

theorem o1_ev_n5 (x n y : Int) (hadd : checkedAdd x 1 = .ok (x + 1)) (hmul : checkedMul x (x + 1) = .ok (x * (x + 1))) (hdiv : checkedEdiv (x * (x + 1)) 2 = .ok y) :
    evalNode [] [] true 20 0 decodedOrgan_1 5 (bindArgs [Value.scalar x] n) 0 8 = .ok (Value.scalar y, 7) := by
  have hb0 : ¬ (20 ≤ 0) := by decide
  have hn4 := o1_ev_n4 x n hadd hmul
  have hl1 := o1_ev_lit1 (bindArgs [Value.scalar x] n) 6 6 (by decide)
  rw [evalNode.eq_2]
  simp only [Nat.reduceAdd, hb0, ↓reduceIte, o1_n5, aluOfNat, hn4, hl1, Bind.bind, Except.bind, scalar_lane0, evalAlu2_div, hdiv]

theorem o1_prog_step (x y : Int) (hadd : checkedAdd x 1 = .ok (x + 1)) (hmul : checkedMul x (x + 1) = .ok (x * (x + 1)))
    (hdiv : checkedEdiv (x * (x + 1)) 2 = .ok y) (hsafe : inSafeI64 y = true) :
    evalProgram decodedOrgan_1 [x] [] [] 20 8 true = .ok (Value.scalar y) := by
  have hn5 := o1_ev_n5 x (Int.ofNat 0) y hadd hmul hdiv
  have hroot : decodedOrgan_1.root = 5 := rfl
  have har : (decodedOrgan_1.returnArity = 1) = True := by decide
  unfold evalProgram
  simp only [List.take, List.map, List.length, hroot, har, hn5, Bind.bind, Except.bind, scalar_lane0, hsafe, ↓reduceIte]

theorem organ1_universal_domain_proof (k : Nat) (hk : (k : Int) ≤ 1000000000) :
    evalProgram decodedOrgan_1 [(k : Int)] [] [] 20 8 true = .ok (Value.scalar (indepSumRec k)) :=
  o1_prog_step (k : Int) (indepSumRec k) (add1_ok k hk) (mul_succ_ok k hk) (div2_ok k) (indepSumRec_inSafeI64 k hk)
