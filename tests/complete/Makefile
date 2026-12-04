.include "../../share/mk/top.mk"

TEST.tests/complete != ls -1 tests/complete/out*.txt
TEST_SRCDIR.tests/complete = tests/complete
TEST_OUTDIR.tests/complete = ${BUILD}/tests/complete

FSM=${BUILD}/bin/fsm

.for n in ${TEST.tests/complete:T:R:C/^out//}

${TEST_OUTDIR.tests/complete}/got${n}.txt: ${TEST_SRCDIR.tests/complete}/in${n}.fsm
	${FSM} -p -t complete ${.ALLSRC:M*.fsm} | ${FSM} -q count \
	> $@

${TEST_OUTDIR.tests/complete}/res${n}: \
	${TEST_SRCDIR.tests/complete}/out${n}.txt \
	${TEST_OUTDIR.tests/complete}/got${n}.txt

TXTTEST_RESULT += ${TEST_OUTDIR.tests/complete}/res${n}

.endfor
