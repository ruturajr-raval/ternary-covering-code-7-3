# The global six-hole search

The four classes in [the plateau data](../data/search/plateau_classes.json)
arose from construction searches. Could an eleven-word code miss fewer than
six targets? Do other classes attain six? The program here finds no smaller
defect and recovers exactly A, B, C and D. It assumes no prescribed core,
column sizes, diameter or shape of the missed set.

This conclusion relies on a finite computation. It is separate from the
archived subcore result and from the faster
[zero-hole check](EMPTY_CELL_SEARCH.md). The source and the reductions
below are provided for independent audit.

## Reproduce

Run `make replay-global-plateau`. It builds a single-threaded C++20
[enumerator](../src/minimum_defect.cpp) and calls a Python
[checker](../tools/verify_defect.py) using the standard library. It takes
a few minutes on a recent CPU and needs no downloaded data or external
solver. The checker uses the existing plateau data to name the recovered
classes. The search uses no reference inputs.

The detailed output in `build/results/minimum-defect.txt` gives the actual
surviving codes. The checker compares all counts with
[the expected report](../evidence/global-plateau.json), including the
number of representatives of each type. To run separate pieces, use
`build/minimum-defect control`, `graph`, `slices`, or `part 7 2` for one
slice size and closest distance. Only a complete run is accepted by the
Python checker.

## 1. Splitting by empty cells

Place the eleven centers in rows. A hole is a target at distance at least
four from every row. Restrict attention to arrays with at most six holes.

Choose two coordinates and one symbol in each. Their cell is empty if no
row has both symbols. Write `l` for the number of rows having one of the
symbols and `h` for the number of holes with this pair of symbols.
Call the cell light if it is empty and `l <= 7`.

- Search every light cell with `l <= 6` or `h <= 3` by erasing its two
  coordinates. A code only needs one such cell to be found here.
- Otherwise every light cell has `l = 7` and contains at least four holes.
  Any two such cells must share a hole. We use this consistency condition
  in a column search. This includes the case with no light cells.

## 2. Searching the erased slice

Normalize a chosen cell to first symbols `00`. Each of the `l` rows with
one zero has a prefix from `01,02,10,20`. Call these rows large. Each
remaining row is small, with prefix `11,12,21,22`. On the chosen slice
the five-coordinate suffixes give radius-two balls of size 51 and
radius-one balls of size 11 respectively. With at most two large rows
their total volume would be at most 201, short of the required 237.

Use the closest-pair normalization and the zero and tie masks from the
[empty-cell argument](EMPTY_CELL_SEARCH.md#a-light-cell-exists). Apply them
to **exactly** `l` large suffixes, for `l = 3,...,7`. Repetitions are
permitted, including distance zero for the closest pair.

For `l < 7` allow six missed suffixes and for `l = 7` allow three. Let
`U` be the remaining uncovered suffixes, `b` the allowance and `r` the
number of small balls left.

1. If `|U| <= b`, try all multisets of the remaining allowed centers.
   Some of these may be irrelevant on this slice but helpful elsewhere.
2. Otherwise at least `|U|-b` suffixes still need covering. Reject if this
   exceeds `11r`, or the sum of the `r` largest current ball gains.
   Repetitions cannot increase the size of a union. Including barred
   candidates in this upper bound is safe.
3. A greedy set in `U` with mutual distances at least three may have at
   most `r+b` members. Each ball covers at most one of them.
4. Sort the small balls by decreasing gain on `U`, breaking ties by index.
   Some ball in the completion has gain at least
   `ceil((|U|-b)/r)`. Branch on the first ball of the completion in this
   order. Exclude only candidates that would have come first, retaining
   the ball just used as a possible later duplicate.

## 3. Restoring the two coordinates

Fix a target suffix. Its nine prefixes form a three-by-three square.
A row at suffix distance at most one covers it entirely. A row at
distance two covers the cross through its prefix. One at distance three
covers just its prefix. Other rows have no effect.

For each square, take the points still missed by the assigned rows.
Optimize the remaining prefixes **within this square**. This is a
relaxation because actual rows must use a common prefix across all squares.

- For the distance-two rows, try all subsets of distinct crosses from
  each prefix type. There is no gain from a repeated cross when an unused
  one of the same type remains. Three large crosses can cover the square
  (for instance `01,02,10`). Two small crosses can cover everything
  except `00` (for instance `11,22`), which no small cross can cover.
  This justifies capping the two counts at three and two.
- Place distance-three singletons on the remaining points of their own
  type. Each type has four possible positions, giving a cap of four.
  Neither type can hit `00` with a singleton.

The minimum remaining loss is tabulated. A separate test uses the
uncapped recurrence of choosing one prefix for one contributor. For every
one of 1,365 vectors of four counts summing to at most eleven and every
one of the 512 initial masks, it verifies that the price is the minimum
of the four child prices. At zero contributors the price is the number
of uncovered points. Induction checks the entire compressed table.

Sum these prices over the 243 suffix targets. Fixing one prefix cannot
decrease this lower bound. Prune above six. Exchanging the erased
coordinates and swapping nonzero symbols in either acts transitively
on both sets of four prefixes, so the first assignment can be fixed.
All later assignments try all four choices. A full assignment has exact
cost. Recheck each survivor directly on all 2,187 targets.

| Large rows | Large tuples | Filled lists | Pass initial price | Surviving lifts |
|---:|---:|---:|---:|---:|
| 3 | 55 | 0 | 0 | 0 |
| 4 | 1,633 | 0 | 0 | 0 |
| 5 | 95,706 | 740 | 740 | 0 |
| 6 | 6,022,052 | 1,575,249 | 233,460 | 0 |
| 7 | 329,962,897 | 41,983,085 | 2,175,825 | 112 |

Each `summary` line records the large count, closest distance, tuple count,
number of partial completions before padding, filled lists, lists passing
the initial price, surviving lifts and distinct output lists. These are
traversal counts. All 112 survivors have six holes.

## 4. Searching the remaining columns

Each column is a partition of the eleven rows. No part can be empty,
since pairing it with a smallest part of another column would give
`l <= 3`. A part of size one misses at least two parts of another
column. Each missed part would need size at least six. Thus all three
parts have size at least two. A partition cannot occur twice because the
two smallest parts sum to at most seven and produce two incompatible
light cells in opposite orders.

Name parts by first occurrence. Try the 22,935 partitions in increasing
lexicographic order. For each pair, disjoint parts of total size below
seven are forbidden. Those of size seven mark the corresponding symbol
in each column. Two marks on the same column must agree, since their cells
share a hole.

In a lexicographically least column-major array over row, column and
letter permutations, columns are sorted, symbols follow first occurrence
and rows are lexicographically sorted. An inversion could be improved by
the corresponding permutation. Impose row order at the next column only
for rows tied on every column so far. This preserves a representative.
There are 3,447 final arrays. Direct Hamming distance gives at least 135
holes on each. This bound is conditional on this relaxed branch.

## 5. Classifying and extending the extremizers

The Python checker computes the six holes of each survivor. A coordinate
and letter permutation sends them to the binary words of weight two on
the first four coordinates followed by `000`. Denote this set by H.
A symmetry preserving H permutes those first four coordinates and the
last three separately. It may complement all four binary coordinates
together, but no proper nonempty subset preserves the middle layer.
It may swap the unused letters independently in the last three coordinates.
The order is `4! * 3! * 2 * 2^3 = 2304`.

The checker generates all images of the four known codes under this group.
The four lists are disjoint. Each transported survivor belongs to one of
them and each list is represented. The full isometry group has order
`7! * 6^7 = 1410877440`.

| Class | Search outputs | Stabilizer | Codes with holes H | Codes in labelled space |
|---|---:|---:|---:|---:|
| A | 16 | 36 | 64 | 39,191,040 |
| B | 48 | 12 | 192 | 117,573,120 |
| C | 32 | 12 | 192 | 117,573,120 |
| D | 16 | 36 | 64 | 39,191,040 |

Thus there are 313,528,320 unordered optimal eleven-word near-covers.
For each of 612,360 possible hole sets there are exactly 512.

A private target of a center is one covered only by that center. Deleting a
center from a twelve-word cover exposes at least six targets. We can now
classify the covers in which equality holds for some center.

The 30 repair centers already observed for H are precisely the two disjoint
radius-one balls about `0000000` and `1111000`. Indeed if the final three
symbols have weight `t`, then at least `1+t` agreements with every binary
weight-two word are needed on the first four coordinates. This is equivalent
to having at least `3+t` zeros or at least `3+t` ones there.

Partition these 30 choices under each near-cover's stabilizer. The numbers
of orbits for A through D are 7, 9, 11 and 7. In every extension all
original centers still have at least 29 private targets, checked by removing
the points covered by the new ball from their old private sets. Thus the
six-private center is unique and forgetting the mark causes no identifications.
This gives exactly 34 isometry classes and 9,405,849,600 labelled unordered
covers **with a six-private center**. Covers without one are outside this
classification.
