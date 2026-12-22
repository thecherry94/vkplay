# Foreword

This book follows one program from an empty window to light that is
simulated ray by ray. The program is called *vkplay*. It is a renderer in
plain Vulkan, and it is still growing: a part of the book is added
whenever a step of the program is finished. The aim is set high, at the
kind of picture that the big studios' games show today. The way there is
taken in small steps, and each step has to work before the next begins.

Most books about graphics are written after the fact, when the author knows
which way was right. This one is written while the code is written. Every
chapter therefore has a section called *What went wrong*. It tells of the
mistakes really made: the [standard formula that created light out of
nothing](../02-real-scenes/02-physically-based-materials.md#what-went-wrong),
the [test that looked at a grid line and saw no
grid](../01-interactive-core/06-textures-and-mipmaps.md#what-went-wrong), the
[day the graphics driver gave
up](../03-first-rays/01-acceleration-structures.md#what-went-wrong). Where
nothing went wrong, it says that too. Those sections are perhaps the most
useful ones. A correct formula can be looked up; how a wrong one looks usually
cannot.

The second thing this book insists on is proof. A picture that looks right
may still be wrong, above all in graphics, where the eye forgives a great
deal. So each chapter also says how its claim was checked: with a number
worked out by hand, with a second program that computes the same thing in
another way, or by breaking the code on purpose to see whether anybody
notices.

The program is built mostly by an AI assistant, Claude, under the
direction of a person who decides where it goes and who flies through the
result. That explains some of its habits. An assistant cannot watch a
window, so the program learned to check itself before it learned to draw.
The habit is a good one for people too.

You will find no copied code here. The listings are taken from the real source
each time the book is made, with their file names and line numbers. What you
read is what runs.