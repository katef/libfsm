# regression tests for anchor syntax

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

# a $ followed on every path by \z, with nothing between which can
# consume input, can't match before a final '\n'
# this extends the consecutive-anchor case across groups,
# anchors and empty nodes
R pcre
~$^\z
+
-\n
-a

# $ matches before a '\n' because of the empty alt
# this is the inverse of the case above, here there is a path withut \z
R pcre
~$(?:\z|)
+a
+a\n
+
+\n

R pcre
~a$()\z
+a
-a\n

R pcre
~\Z\A\z
+
-\n

R pcre
~(a$)\z
+a
-a\n

# rewrite_concat() collapses anchors before it removes the empty
# group between them
R pcre
~a$(?:)\z
+a
-a\n

# a repeated subexpression which always consumes input and is
# anchored can't match multiple instances of the subexpression.
# subsequent ^ anchors follow consumed input, or the subsequent iterations
# consume input after an end anchor.
R pcre
~(^a){2}
-
-\n
-a
-a\n
-\na
-a\n\n
-aa
-aa\n
-a\na
-ba
-ab

R pcre
~(a$){2}
-
-\n
-a
-a\n
-\na
-a\n\n
-aa
-aa\n
-a\na
-ba
-ab

R pcre
~(a\z){2}
-
-\n
-a
-a\n
-\na
-a\n\n
-aa
-aa\n
-a\na
-ba
-ab

R pcre
~^(?:^a){2,3}
-
-\n
-a
-a\n
-\na
-a\n\n
-aa
-aa\n
-a\na
-ba
-ab
-aaa
-a\na\n

# the anchor is optional here, so this is satisfiable
R pcre
~(^a?){2}
+
+\n
+a
+a\n
+\na
+a\n\n
+aa
+aa\n
+a\na
+ba
+ab
+b
+\n\n

R pcre
~(^ab$){2,}
-
-\n
-ab
-ab\n
-\nab
-ab\n\n
-ab\nab
-ab\nab\n
-abab
-xab
-abx

R pcre
~(ab$){2,}
-
-\n
-ab
-ab\n
-\nab
-ab\n\n
-ab\nab
-ab\nab\n
-abab
-xab
-abx

R pcre
~(^ab$){1,}
+ab
+ab\n
-
-\n
-\nab
-ab\n\n
-ab\nab
-ab\nab\n
-abab
-xab
-abx

R pcre
~(^$){2,}
+
+\n
-\n\n
-a
-a\n
-\na
-ab
- 

# and again, but this time with literal newlines.
# the idea here is that these fold into the subsequent instances
# when repeating a subexpression. so e.g. for (?:\n$){2} this *can*
# match two newlines, one for the literal and one for the anchor.

R pcre
~(^\n){2}
-
-\n
-\n\n
-\n\n\n
-\n\n\n\n
-a
-a\n
-\na
-a\n\n
-\n\na
-a\n\na
-\na\n

# XXX: unsupported
#R pcre
#~(\n$){2}
#+\n\n
#+\n\n\n
#+\n\n\n\n
#+a\n\n
#-
#-\n
#-a
#-a\n
#-\na
#-\n\na
3-a\n\na
#-\na\n

R pcre
~(\n\z){2}
-
-\n
-\n\n
-\n\n\n
-\n\n\n\n
-a
-a\n
-\na
-a\n\n
-\n\na
-a\n\na
-\na\n

R pcre
~^(?:^\n){2,3}
-
-\n
-\n\n
-\n\n\n
-\n\n\n\n
-a
-a\n
-\na
-a\n\n
-\n\na
-a\n\na
-\na\n

R pcre
~(^\n?){2}
+
+\n
+\n\n
+\n\n\n
+\n\n\n\n
+a
+a\n
+\na
+a\n\n
+\n\na
+a\n\na
+\na\n

R pcre
~(^\n$){2,}
-
-\n
-\n\n
-\n\n\n
-\n\n\n\n
-a
-a\n
-\na
-a\n\n
-\n\na
-a\n\na
-\na\n

# XXX: unsupported
#R pcre
#~(\n$){2,}
#+\n\n
#+\n\n\n
#+\n\n\n\n
#+a\n\n
#-
#-\n
#-a
#-a\n
#-\na
#-\n\na
#-a\n\na
#-\na\n

R pcre
~(^\n$){1,}
+\n
+\n\n
-
-\n\n\n
-\n\n\n\n
-a
-a\n
-\na
-a\n\n
-\n\na
-a\n\na
-\na\n

# overlaps between the substrings matching for literal subexpressions
# and an immediately following $ anchor

R pcre
~(x\n$){2}
-
-\n
-x\n
-x\nx\n

R pcre
~(\n\n$){2}
-\n\n
-\n\n\n

