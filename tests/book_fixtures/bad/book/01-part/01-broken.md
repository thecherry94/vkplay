# Broken on purpose

A chapter in which every reference but the last is wrong in a different
way. `tests/book_check_selftest.cmake` runs the book check on it and
requires each one to be reported.

## Why

No space after the colon: {{code:src/fake.cpp#good}}

## The idea

Misspelt kind: {{cdoe: src/fake.cpp#good}}

## The details

Capitalised kind: {{Code: src/fake.cpp#good}}

## In our code

Only one closing brace: {{code: src/fake.cpp#good}

A drawing that does not exist: {{diagram: diagrams/none.svg}}

A drawing outside its folder: {{diagram: figures/drawn.svg}}

## Checking it

The end marker comes before the begin marker: {{code: src/fake.cpp#reversed}}

The markers are only mentioned in a sentence: {{code: src/fake.cpp#prose}}

## What went wrong

The begin marker appears twice: {{code: src/fake.cpp#twice}}

## Further reading

This one is fine and must not be reported: {{code: src/fake.cpp#good}}
