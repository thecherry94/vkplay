// Not compiled. Source file for tests/book_fixtures/bad: region markers that
// are wrong in different ways, and one that is right.

// book-end: reversed
int reversed;
// book-begin: reversed

// The markers "book-begin: prose" and "book-end: prose" are only mentioned here.

// book-begin: twice
// book-begin: twice
int twice;
// book-end: twice

// book-begin: good
int good;
// book-end: good
