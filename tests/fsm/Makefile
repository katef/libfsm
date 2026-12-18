.include "../../share/mk/top.mk"

TEST.tests/fsm != ls -1 tests/fsm/out*.fsm tests/fsm/out*.err
TEST_SRCDIR.tests/fsm = tests/fsm
TEST_OUTDIR.tests/fsm = ${BUILD}/tests/fsm

FSM=${BUILD}/bin/fsm

.for n in ${TEST.tests/fsm:T:Mout*.fsm:R:C/^out//}

${TEST_OUTDIR.tests/fsm}/got${n}.fsm: ${TEST_SRCDIR.tests/fsm}/in${n}.fsm
	${FSM} -p ${.ALLSRC:M*.fsm} \
	> $@

${TEST_OUTDIR.tests/fsm}/res${n}: \
	${TEST_SRCDIR.tests/fsm}/out${n}.fsm \
	${TEST_OUTDIR.tests/fsm}/got${n}.fsm

FSMTEST_EQUAL += ${TEST_OUTDIR.tests/fsm}/res${n}

.endfor

.for n in ${TEST.tests/fsm:T:Mout*.err:R:C/^out//}

${TEST_OUTDIR.tests/fsm}/got${n}.err: ${TEST_SRCDIR.tests/fsm}/in${n}.fsm
	${FSM} -p ${.ALLSRC:M*.fsm} \
	2> $@; [ $$? -ne 0 ]

${TEST_OUTDIR.tests/fsm}/res${n}: \
	${TEST_SRCDIR.tests/fsm}/out${n}.err \
	${TEST_OUTDIR.tests/fsm}/got${n}.err

FSMTEST_ERROR += ${TEST_OUTDIR.tests/fsm}/res${n}

.endfor
