# Various tests for regressions

# off-by-one error in VM IR assembly
R pcre
O &
O +e
~^\xff
+\xff

R pcre
O &
~|
+xyz

R pcre
O &
~
+xyz

# vmc generated strncmp() with an embedded \0
R pcre
~^a\x00bcd$
-a
-a\0
-a\x00
# these would differ per -k IO API, which we don't have a way
# to handle within the .tst format:
#-a\0bcd # -k str
#+a\0bcd # -k pair

# for most codegen languages, examples output as "..." with escaping
# for the quotes, as if that were a string within the language.
# however these are within comments, and when these aren't single-line
# comments, we also need to handle ending the comment somehow.
R pcre
~x*/ case S0: exit(-2); /*
+/ case S0: exit-2; 
+xxxx/ case S0: exit-2; ////
-x

# a tombstone alt means the whole subexpression matches nothing.
# we have test coverage for [^\x00-\xff] elsewhere, here it's
# important that we get it in an alt.
R pcre
~^(?:a|[^\x00-\xff])$
+a
-

R pcre
~^(?:[^\x00-\xff]|a|b)$
+a
+b
-

R pcre
~^x(?:a|[^\x00-\xff])*y$
+xy
+xaay
-x

R pcre
~^(?:[^\x00-\xff]|)$
+
-a

# for -l rust, a fetch followed by a fetch left the first `c` unused
# this doesn't apply for the vmc codegen because its declaration is
# scoped to the entire function
R pcre
~^(?s).a
+\na
+xa
-a
-xb

# for -l rust, unused _c from a fetch followed by an unconditional branch
R pcre
~^(?s)(..)*$
+
+ab
+abcd
-a
-abc

# regression for \z and $ comparing equal in AST deduplication
# this caused \z|$ to be constructed as just \z
R pcre
~^(\z|$)
+\n
+
-a
-b

R pcre
~a(\z|$)
+a\n
+aa\n
+ba\n
+a
+aa
-
-b

R pcre
~(\z|$)^
+\n
+
-a
-b

# regression for consecutive end anchors collapsing to the first anchor,
# this caused $\z to be constructed as just $
R pcre
~a$\z
-a\n
-aa\n
-ba\n
+a
+aa
-
-b

R pcre
~^$\z
-\n
+
-a
-b

R pcre
~$\z^
-\n
+
-a
-b

# 0x80..0xff are out of range for a signed char
R pcre
~^(?:[\x80-\x90]x|\x91|\x80\x81\x82abc)$
+\x85x
+\221
+\200\201\202abc
-\x92
-\x80\x81\x82ab

# branch out of range for int16_t v1 encoding
R pcre
~^(?:a|b[cegikmoqsuwACEGIKMOQSUW]{500}y)*$
+bccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccy
+abccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccya
-bccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccyb

