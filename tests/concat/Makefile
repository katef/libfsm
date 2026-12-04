.include "../../share/mk/top.mk"

TEST.tests/concat != ls -1 tests/concat/out*.fsm
TEST_SRCDIR.tests/concat = tests/concat
TEST_OUTDIR.tests/concat = ${BUILD}/tests/concat

FSM=${BUILD}/bin/fsm

.for n in ${TEST.tests/concat:T:R:C/^out//}

${TEST_OUTDIR.tests/concat}/got${n}.fsm: ${TEST_SRCDIR.tests/concat}/in${n}a.fsm ${TEST_SRCDIR.tests/concat}/in${n}b.fsm
	${FSM} -p -t concat ${.ALLSRC:M*.fsm} \
	> $@

${TEST_OUTDIR.tests/concat}/res${n}: \
	${TEST_SRCDIR.tests/concat}/out${n}.fsm \
	${TEST_OUTDIR.tests/concat}/got${n}.fsm

FSMTEST_RESULT += ${TEST_OUTDIR.tests/concat}/res${n}

.endfor
