# regression tests for pcre bugs

R pcre

# this produces IR_NONE
~|
+
+xyz

# so does this
~(x^)?
+
+xyz

~^$|^$
+
-xyz

# avoid generating trigraphs (!) in strncmp()/memcmp() for inlined strings
~^abc\?\?-$
+abc??-
-abc???-
-abc~
-abc

# an escaped non-alphanumeric character in a class may be a range endpoint
~^[\]-a]$
+]
+^
+a
-\\
-b

~^[!-\]]$
+!
+\\
+]
-^

~^[\/-1]$
+/
+0
+1
-.
-2

~^[\ -"]$
+\x20
+!
+"
-#
