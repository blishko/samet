; (not (=> a b)) is a conjunction
(set-option :produce-proofs true)
(set-logic QF_LRA)
(declare-fun a () Bool)
(declare-fun b () Bool)
(assert (not (=> a b)))
(assert (or (not a) b))
(check-sat)
(get-proof)
