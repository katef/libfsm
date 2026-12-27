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

# Required repeats of a consuming anchored group cannot match.
R pcre
~(^ab$){2,}
-ab
-

R pcre
~(ab$){2,}
-ab
-abab

R pcre
~(^ab$){1,}
+ab
-

R pcre
~(^$){2,}
+
-ab

