# Exhaustive search by empty two-column cells

This is a standalone check of the size-11 case in the [research plan](RESEARCH_PLAN.md).
It does not assume a core, a diameter bound, distinct projected rows, or the
historical lower bound. The search returns no cover. Together with the
[12-word construction](../data/baseline_code_12.txt) this gives
`K_3(7,3) = 12`, subject to audit of the reduction and implementation.
The archived subcore report has its own scope.

## Replay

Run `make replay-empty-cell` with a C++20 compiler. The target compiles
[the enumerator](../src/empty_cell_search.cpp), checks the controls, runs
both branches, and compares the complete output with
[the transcript](../evidence/empty-cell.txt). No external solver or data
download is needed. To examine one branch at a time, run

```sh
make build/empty-cell-search
build/empty-cell-search --self-test-only
build/empty-cell-search --empty
build/empty-cell-search --graph
```

A counterexample prints its row values as base-ten integers and terminates
with an error. Convert each to a seven-digit ternary word, including leading
zeros. A working implementation must also accept the 12-row positive control.

## Split on two columns

Write the code as an 11 by 7 array. A smaller code can be extended to 11
rows without losing coverage. Permuting rows or columns and relabeling
symbols within columns preserves coverage.

Choose two columns and one symbol in each. Write A and B for the sets of
rows carrying the chosen symbols. The cell is empty if A and B are
disjoint. Call it light if it is empty and their sizes sum to at most 7.
Either a light cell exists or every disjoint pair has size sum at least 8.

### A light cell exists

Make the chosen columns the first two, and the chosen symbols zero. In the
slice beginning with `00`, a row in A or B already has one mismatch.
Its five-symbol tail can cover a ball of radius 2. Every other row already
has two mismatches and contributes a ball of radius 1. Enlarge any necessary
radius-1 balls to obtain exactly seven radius-2 slots and four radius-1
slots. This only relaxes the slice condition. The first two columns will
be reassigned from scratch, allowing every subset of the seven slots
to remain large.

1. **Seven nominally large tails.** Choose a closest pair. Translate the
   first tail to zero and make the second consist of ones in the least
   significant d positions and zeros elsewhere. This includes d = 0.
   Every other tail has at least d nonzero digits, so its numeric value
   is at least the second value. Keep the rest in nondecreasing order,
   allowing equality. Require distance at least d from every earlier tail.
2. **Remaining coordinate symmetry.** Among completions take the smallest
   sorted sequence of numeric tail values obtainable while preserving the
   chosen pair. In a coordinate still zero on all preceding tails, the
   first nonzero digit must be 1. Swapping 1 and 2 would otherwise decrease
   the sequence. Within any adjacent pair of coordinates with identical
   histories, the next digit in the less significant position must be at
   least the digit in the more significant one. Interchanging the positions
   would otherwise decrease the sequence. Sorting the remaining tails again
   can only decrease it further. These are the two masks in `Cube::legal`.
   They preserve at least one representative of each possible solution.
3. **Four small tails.** Take the first uncovered word z. Some remaining
   tail must be one of the 11 words at distance at most 1 from z. Try
   all of them in turn. Each can remove at most 11 holes. Also, repeatedly
   take a remaining hole and discard all holes within distance 2 of it.
   The selected holes are pairwise at distance at least 3, so each needs
   a different small ball. Prune only if either bound exceeds the number
   of available slots. On early completion, fill unused slots with all
   multisets of arbitrary tails, including repeats. These slots have no
   prefix labels yet.

### Restoring the erased columns

For each five-symbol query z, a tail within distance 1 covers every prefix.
For all other queries record the row masks D2 and D3 at distances 2 and 3.
For any prefix, D2 needs a match in at least one of the erased positions
and D3 needs both.

- Choose the actual large support U inside the seven slots. It must meet
  every D2 to cover prefix `00`. Singleton intersections with the seven
  slots can be forced. Split U into A and B in every way up to exchanging
  the columns.
- For prefixes `01` and `02`, a D2 row in A covers both. Otherwise each
  symbol must appear in the second column on the set
  `(D2 union (D3 intersect A)) minus B`. Enumerate all two-colorings
  of the complement of B meeting these requirements. Exchange A and B
  for the first column. Interchanging 1 and 2 in either column is a
  symmetry, even if one color is absent.
- Combine each surviving pair of colorings. Compute distances to all
  2,187 words directly.

The run visits 329,962,897 nominal tuples, with repetitions across
symmetries. There are 463,795 completed tail lists after filling empty
slots and 463,972 choices of U. Only 30 lifts pass both coloring tests.
All fail direct coverage. In the transcript, `full-j` counts search paths
that first cover the slice with j unspecified small slots, before filling
them. These counts refer to this traversal, not to isometry classes.

### No light cell exists

A part of size at most 1 would miss at least two parts in a different
column. Both missed parts would need size at least 7, an impossibility.
If any part has size 2, each other column has a part of size at least 6.
Since the other two parts sum to at most 5 and each has size at least 2,
one has size 2. Applying the same argument back to the first column leaves
only shapes (2,2,7) and (2,3,6). If all parts have size at least 3 the
only shapes are (3,3,5) and (3,4,4).

Enumerate partitions of the eleven labeled rows separately for these two
families. Order equal-sized parts by mask. Two columns are adjacent exactly
when every disjoint pair of parts has size sum at least 8. No partition
is adjacent to itself, since its two smallest parts are disjoint and sum
to at most 7. Thus the columns must form a seven-clique.

In each family, take the first shape present in the order above. One
partition of that shape can be fixed to the first enumerated partition
by permuting rows. All remaining columns can then be sorted freely by
partition index. At each step intersect the pool of later columns with
the neighbors of the chosen column. Check all complete cliques directly.

The two families contain 5,610 and 10,395 partitions. After fixing one
column the first family has no seven-clique and the second gives 2,874.
Even the best of these misses 198 words. This last figure concerns the
no-light-cell branch only.

## Controls and scope

The built-in fixture matches `data/baseline_code_12.txt`. Direct checks
accept it and reject all twelve single-row deletions. It has 18 empty
cells, six each with support size 7, 8 and 9. The lift control starts
with nine nominally large slots for each cell, so the first two groups
also exercise demotion. All 18 recover a cover.

Only feasibility is tested. The six-hole optimum for a specified subcore
is a different question. This calculation does not certify the minimum
number of holes over all sets of eleven words.
