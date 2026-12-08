.include "../../share/mk/top.mk"

TEST.tests/print != ls -1 tests/print/in*.re tests/print/in*.fsm
TEST_SRCDIR.tests/print = tests/print
TEST_OUTDIR.tests/print = ${BUILD}/tests/print

RE=${BUILD}/bin/re

# nb. -c means the opposite for fsm(1) vs. re(1),
# TODO: make it the same for both
PRINT_FLAGS.consolidated =
PRINT_FLAGS.unconsolidated = -c

# these tests expect no output, they're for sanitizer coverage (and exit status) only.

.for n in ${TEST.tests/print:T:Min*.re:R:C/^in//}

.for lang in api awk c dot fsm go ir irjson json llvm rust sh vmc vmdot vmops_c vmops_h vmops_main
.for edges in consolidated unconsolidated

${TEST_OUTDIR.tests/print}/res-${lang}-${edges}${n}: ${TEST_SRCDIR.tests/print}/in${n}.re
	( ${RE} -r pcre ${PRINT_FLAGS.${edges}} -py -l ${lang} -k str ${.ALLSRC:M*.re} \
		> ${TEST_OUTDIR.tests/print}/got-${lang}-${edges}${n} && echo PASS || echo FAIL ) \
	> $@

test:: ${TEST_OUTDIR.tests/print}/res-${lang}-${edges}${n}

.endfor
.endfor

.for lang in abnf ast dot pcre tree

${TEST_OUTDIR.tests/print}/res-ast-${lang}${n}: ${TEST_SRCDIR.tests/print}/in${n}.re
	( ${RE} -r pcre -y -l ${lang} ${.ALLSRC:M*.re} \
		> ${TEST_OUTDIR.tests/print}/got-ast-${lang}${n} && echo PASS || echo FAIL ) \
	> $@

test:: ${TEST_OUTDIR.tests/print}/res-ast-${lang}${n}

.endfor

.endfor

.for n in ${TEST.tests/print:T:Min*.fsm:R:C/^in//}

.for lang in abnf ast dot pcre tree

${TEST_OUTDIR.tests/print}/res-ast-${lang}${n}: ${TEST_SRCDIR.tests/print}/in${n}.fsm
	( ${RE} -f -l ${lang} ${.ALLSRC:M*.fsm} \
		> ${TEST_OUTDIR.tests/print}/got-ast-${lang}${n} && echo PASS || echo FAIL ) \
	> $@

test:: ${TEST_OUTDIR.tests/print}/res-ast-${lang}${n}

.endfor

.endfor
