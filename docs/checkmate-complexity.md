# Checkmate detection in 5D Chess is coNP-complete on 8×8 boards

Research report · 17 December 2026 · Draft for review

## 1. The decision problem

Given a finite 5D Chess position at the start of a turn, is the player to
move checkmated? In the positions below, every legal action must contain
the same moves. The order in which they create timelines determines
whether White can submit.

We follow [Branched 5DPGN terminology](branched-5dpgn.md#terminologies)
for *move*, *action*, *White's board* and *Black's board*. The
[mechanics](5d-chess-mechanics.md) define the
[Present](5d-chess-mechanics.md#4-the-present-and-the-player-taking-a-turn),
[legal submission](5d-chess-mechanics.md#8-completing-a-turn) and
[check and checkmate](5d-chess-mechanics.md#9-check-checkmate-and-stalemate).
In particular, checkmate requires both check and the absence of a legal action.

**Input size.** We measure the length in bits of an explicit encoding of
the position. It lists every board, including historical boards, with its
timeline, turn number, color, piece placement and movement rights, together
with the timeline layout and player to move. Coordinates are integers
written in binary. The number of timelines and the length of each history
are unbounded. The board dimensions are fixed.

We admit the [custom positions of section 11](5d-chess-mechanics.md#11-custom-positions-and-mathematical-generalizations).
The position must be structurally valid and neither player may have an
immediate capture of an enemy royal from an actual endpoint. The check
test instead uses a hypothetical skip on all active boards at the Present.
Thus an admissible position can be in check. We do not require a history
of legal play from a particular opening.

**Theorem.** Checkmate detection for explicitly encoded 8×8 custom positions
in 5D Chess is coNP-complete under polynomial-time many-one reductions.

Moreover, our construction satisfies all of the following restrictions.

- Each timeline initially consists of a single board at turn 1.
- All original timelines are active, all of White's boards are at the
  Present, and White is in check.
- The initial position uses only kings, knights, pawns and bishops, in
  15 fixed board layouts.

### Related work

In [*Checkmate*, “Theoretical Complexity”](https://5d-chess.fandom.com/wiki/Checkmate#Theoretical_Complexity)
on the *5D Chess Wiki*, tesseract studies two special cases of finding a
legal action on boards of size at most 8×8.

When all playable boards are at the Present and branching is forbidden,
tesseract gives an algorithm that runs in linear time in the number of
timelines. It scans the timelines in order. At each step it records which
combinations of moves and threats across the boundary are still possible.
The fixed board size bounds the number of combinations independently of
the number of timelines.

For the case where each timeline has exactly one possible move and that
move branches, tesseract sketches a polynomial-time algorithm. The task
is to order the new boards so that no king is exposed. There are only
finitely many board layouts, so a dynamic program can keep a count of
how many boards of each layout it has used.

Our construction shows why extending this second approach requires care.
A jump to another timeline creates a branch only after the destination
board has become historical. This imposes an order on the moves within
each group of timelines. Even when the new boards are known in advance,
their multiplicities alone cannot tell us which orders are possible.

For example, consider two ways of grouping the same four letters into
words. In each case we want to read `abab` while preserving the order
within each word.

| Input words | Can we read `abab`? |
|---|---|
| `b`, `aba` | Yes. Read `aba` from the second word, then `b` from the first. |
| `a`, `bba` | No. We must take the first `a` from the first word, leaving `bba`. |

In the [construction below](#3-constructing-the-position), a letter's
board layout depends only on the letter and its index within its word
modulo four. Both examples have `a` and `b` at index 0, `b` at index 1
and `a` at index 2. They therefore give the same four layouts
$B[0,a], B[0,b], B[1,b], B[2,a]$. The other layouts also occur with
the same multiplicities because the word lengths agree. Only the second
position is checkmate.

### Membership in coNP

Malformed and inadmissible inputs can be rejected
in polynomial time. On admissible inputs, a negative answer means either
the player is out of check or there is a legal action. The first condition
can be tested directly. For the second, a certificate lists the moves in
order, including promotion choices. By the
[action length bound](5d-chess-mechanics.md#105-a-finite-bound-on-the-length-of-one-action),
an action on $t$ initial timelines has at most $t$ moves. Each move consumes
at least one endpoint of the mover's color and creates only boards of the
opposite color. At most $2t$ boards are added. The verifier checks each
move, updates the timelines and the Present, then checks submission.
For both the hypothetical skip and the final safety test it suffices to
examine potential captures from endpoints to explicitly stored boards.
A missing intermediate board stops a sliding ray, so even large coordinate
gaps require no scan across empty time. The certificate length and the
verification time are polynomial in the input size.

## 2. Constrained shuffle

**Input.** A list of words over the alphabet $\{a,b\}$.

**Problem.** Can we interleave all the words, preserving the order of the
letters within each word, to obtain a word in $(ab)^\ast$? Equivalently,
repeatedly take the first remaining letter of any nonempty word and append
it to the output. The goal is to use every letter and produce a sequence
of copies of `ab`.

For example, `aa` and `bb` can produce `abab`, whereas the single word
`abba` cannot, despite having the same letter counts.

Antoine Amarilli and Charles Paperman prove NP-hardness in Theorem 3.6 of
[*Topological Sorting with Regular Constraints*](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ICALP.2018.115),
ICALP 2018, article 115. The [full version](https://arxiv.org/pdf/1707.04310)
gives the proof in Appendix B.4. The sequence of chosen word indices is
an NP certificate, so this problem is NP-complete.

We may assume that the list and each of its words are nonempty and that
the total counts of `a` and `b` are equal **across the list**. Delete empty
words. If no letters remain, replace the instance by the one-word yes-instance
`ab`. If the counts differ, replace it by the one-word no-instance `ba`.

The reduction makes White's legal actions correspond to successful
interleavings. The first move in each block prepares the block. Each
subsequent move in it contributes one letter.

| Constrained shuffle | 5D Chess |
|---|---|
| One input word | A block of consecutive timelines |
| A letter at index $i$ | A branching move that copies the board encoding that letter |
| Taking the next letter of a word | Playing the next branching move in its block |
| Preserving order within a word | A king must depart before the next king can branch onto its original board |
| The output word | The letters on the new timelines, read in creation order |
| Acceptance | White can submit because the Present has shifted and Black cannot capture a White king |

## 3. Constructing the position

### Coordinates and board layouts

The diagram superimposes the squares used by the different layouts.
$K[r,c]$ is a possible White king square. $N[r]$ and $F[r]$ are Black
knight squares. The index $r$ is always read modulo four, and $c$ is
either `a` or `b`.

```text
      a        b        c        d        e        f        g        h
  +--------+--------+--------+--------+--------+--------+--------+--------+
8 |        |  F[2]  |        |        |        |  F[3]  |        |        | 8
  +--------+--------+--------+--------+--------+--------+--------+--------+
7 |        |        |        |        |        |        |        |        | 7
  +--------+--------+--------+--------+--------+--------+--------+--------+
6 |        | K[2,b] |        |        |        | K[3,b] |        |        | 6
  +--------+--------+--------+--------+--------+--------+--------+--------+
5 | K[0,a] |        |  N[1]  |        | K[1,a] |        |  N[2]  |        | 5
  +--------+--------+--------+--------+--------+--------+--------+--------+
4 |        |  N[3]  |        | K[2,a] |        |  N[0]  |        | K[3,a] | 4
  +--------+--------+--------+--------+--------+--------+--------+--------+
3 |        |        | K[0,b] |        |        |        | K[1,b] |        | 3
  +--------+--------+--------+--------+--------+--------+--------+--------+
2 |        |        |        |        |        |        |        |        | 2
  +--------+--------+--------+--------+--------+--------+--------+--------+
1 |        |        |  F[0]  |        |        |        |  F[1]  |        | 1
  +--------+--------+--------+--------+--------+--------+--------+--------+
      a        b        c        d        e        f        g        h
```

| $r$ | $K[r,a]$ | $K[r,b]$ | $N[r]$ | $F[r]$ |
|---:|:---:|:---:|:---:|:---:|
| 0 | a5 | c3 | f4 | c1 |
| 1 | e5 | g3 | c5 | g1 |
| 2 | d4 | b6 | g5 | b8 |
| 3 | h4 | f6 | b4 | f8 |

The knight on $N[r]$ enforces the order of moves. A knight on $F[r]$
attacks $K[r,b]$ on an adjacent timeline. Since the next letter in the
interleaving can come from any index of another word, every `b` layout
includes **all four** knights on $F[0],\ldots,F[3]$.

A layout specifies the pieces on one board. All first-move rights are absent.

| Layout | Piece placement |
|---|---|
| $D$ | Fill with White pawns. Empty b4 and replace the pawn on b3 by a White bishop. |
| $B[r,c]$ | Fill with White pawns. Replace the pawns on $K[r,c]$ and $N[r]$ by a White king and a Black knight respectively. If $c=b$, replace four more pawns by Black knights on $F[0],\ldots,F[3]$. |
| $G[r]$ | A single Black knight on $N[r]$. |
| $E$ | Empty. |
| $F$ | Only the four Black knights on $F[0],\ldots,F[3]$. |

### One block per word

Each timeline initially contains one board. Place $D$ and every $B[r,c]$
at $(T,C)=(1,\mathrm{White})$, and place $G[r]$, $E$ and $F$ at
$(T,C)=(1,\mathrm{Black})$. Read the timelines from left to right in
increasing order of $L$.

For a word $w=c_0\cdots c_{m-1}$, set $c_m=a$ for the construction only.
The block consists of

$$
D,\quad B[0,c_0],\quad \ldots,\quad B[m-1,c_{m-1}],\quad
B[m,a],\quad G[m+1],\quad E,\quad E.
$$

The extra $B[m,a]$ supplies the last moving king. No branch copies this
board, so it contributes no letter. For example, the block for `ab` is

$$
D,\quad B[0,a],\quad B[1,b],\quad B[2,a],\quad G[3],\quad E,\quad E.
$$

The knight on b4 of $G[3]$ attacks the king on d4 of $B[2,a]$ if that
board advances with the king still there.

Concatenate the blocks and append a single $F$ at the right end. If the
number of boards is even, prepend one $E$. Give the resulting odd number
of boards consecutive timeline coordinates $-h,\ldots,0,\ldots,h$.
White creates new timelines at $h+1,h+2,\ldots$, immediately after $F$.

### Admissibility, check and the Present

All original timelines are active by symmetry. The Present is
$(1,\mathrm{White})$. White has no Black royal to capture, and none of
Black's boards contains a White king. This verifies the initial exposure
restriction. After the hypothetical skip, the knight on $G[m+1]$ in
each block can capture the king on $K[m,a]$, as verified in Lemma 1.
White is therefore in check.

Every move White makes targets one of White's boards at turn 1 and creates
one or two of Black's boards at turn 1. Creating timelines only on the
positive side leaves every original timeline active by the
[activity formula](5d-chess-mechanics.md#32-active-timelines).
Hence the Present changes to $(1,\mathrm{Black})$ exactly when **every
original timeline ending on White's board has advanced**. Even inactive
timelines participate in the final test for royal exposure.

## 4. Correctness

Fix one block. Let $B_i$ denote the particular board with layout $B[i,c_i]$
at index $i$ of this block, for $0\leq i\leq m$. Board indices count from
zero to $m$. Only the first index inside square brackets is reduced modulo
four. For instance, $B_0$ and $B_4$ occupy different timelines even if
they have identical layouts.

### Where each king can move

**Lemma 1.** While $B_i$ is available as a source, the king on $K[i,c_i]$
has exactly one geometrically possible move. At $i=0$ it jumps to b4 on
$D$. At $i>0$ it jumps to $B_{i-1}$ and captures the knight on $N[i-1]$.
Moreover, a Black knight on $N[i+1]$ on the following timeline attacks
$K[i,c_i]$ once both squares are on Black's boards.

**Proof.** White's boards remain unchanged throughout the turn. Advancing a
timeline makes its original board historical but leaves it available as a
destination. Every new board is Black's. Thus a White piece can change
timeline, file or rank, but cannot change turn number.

The table gives the relevant squares on three consecutive timelines.
For $i=0$ the destination b4 on $D$ is empty.

| $i\bmod 4$ | Destination on the preceding timeline | $K[i,a]$ or $K[i,b]$ | $N[i]$ | $N[i+1]$ on the following timeline |
|---:|:---:|:---:|:---:|:---:|
| 0 | b4 | a5, c3 | f4 | c5 |
| 1 | f4 | e5, g3 | c5 | g5 |
| 2 | c5 | d4, b6 | g5 | b4 |
| 3 | g5 | h4, f6 | b4 | f4 |

For either king square in each row, the destination differs by one file
and one rank. Together with one step to the preceding timeline, this is a
king move. The square $N[i+1]$ differs by two files or two ranks, with
the other coordinate unchanged. Together with one step from the following
timeline, this is a knight attack.

The king cannot reach $N[i+1]$ or $N[i]$. The four squares $F[r]$ are
on ranks 1 and 8, at least two ranks from the king. A king can change $L$
by at most one. Apart from the stated destination, every square it can
reach on White's boards is White-occupied. In particular, the king has no
physical move.

There is no move from $D$. Its only empty square, b4, is off the bishop's
diagonals. The bishop on b3 occupies the only square from which a White
pawn could push to b4. There is no enemy to capture on $D$ and no White
board to its left for a pawn to enter. A bishop step toward $B_0$ would
first encounter a3, c3, b2 or b4 there, all White-occupied. In the opposite
direction there is no adjacent White board.

Pawns on the $B_i$ can sometimes capture physically. The pawn on b4 of
$B_0$ can also enter b4 on $D$. No pawn has a double step or en passant,
and a pawn capture across timelines requires a change of turn number.
The next lemma excludes the remaining pawn moves. $\square$

### Why the kings must depart

**Lemma 2.** In every legal action the king on $K[i,c_i]$ departs from
$B_i$ and the successor of $B_i$ on the same timeline retains the Black
knight on $N[i]$, for every $0\leq i\leq m$.

**Proof.** Proceed by descending induction from $m$ to zero. At $i=m$,
the knight on $N[m+1]$ is already on Black's board $G[m+1]$. White
cannot move or capture it. For $i<m$, the induction hypothesis gives
the same fact at submission for the knight on $N[i+1]$ on the successor
of $B_{i+1}$.

The timeline of $B_i$ must advance. If a pawn moves from $B_i$ or a
piece arrives on it, its successor still contains the White king on
$K[i,c_i]$. By Lemma 1 the knight on $N[i+1]$ can capture that king.
No piece can block a knight attack, and White cannot advance the successor
a second time. The king must therefore move. Its only move is a departure,
which leaves the knight on $N[i]$ in place. A later capture on a branch
changes only the new copy. $\square$

The induction goes backwards through the word. It proves what must have
happened by submission without assuming the order of moves. Advancing the
Present alone would allow a jump to advance two boards while leaving one
king in place.

### The order of moves within a block

**Lemma 3.** Let $M_i$ be the move of the king from $K[i,c_i]$ on $B_i$.
Every legal action plays the moves of each block in the order

$$
M_0 < M_1 < \cdots < M_m.
$$

Exactly $M_1,\ldots,M_m$ branch. Conversely, every interleaving of these
chains is playable up to the royal safety test at submission.

**Proof.** A [jump to an endpoint](5d-chess-mechanics.md#62-superphysical-move-to-an-endpoint)
advances both timelines. If $M_{i+1}$ preceded $M_i$, it would advance
$B_i$ and eliminate the source required for $M_i$ by Lemma 2. No other
move could have advanced $B_i$ earlier for the same reason.

Since $D$ has no move and every $B_i$ must supply its king move, $M_0$
is the only possible arrival on $D$. It advances both $B_0$ and $D$.
For $i\geq 1$, $M_i$ lands on the original $B_{i-1}$ after $M_{i-1}$
has advanced that timeline. This [jump to a historical board](5d-chess-mechanics.md#63-superphysical-move-to-a-historical-board)
creates a new timeline. All White sources are now accounted for.

Conversely, in any interleaving preserving these orders, each source is
available when needed and each destination has precisely the status just
described. Different blocks use disjoint sets of White's boards. Branches
add only Black's boards, and temporary exposure is allowed during a turn.
After the last move every mandatory timeline has advanced. $\square$

Read the branches in creation order, omitting each $M_0$. The branch
created by $M_{i+1}$ contributes $c_i$ to the output word. It copies
the **original** $B_i$, so the new board contains two White kings.

- The king on $K[i,c_i]$ is still present in the copy, even though $M_i$
  removed it from the successor on the original timeline.
- The king arriving from $B_{i+1}$ occupies $N[i]$ after capturing the
  Black knight there.

The only Black pieces on this copy are the four knights on $F[r]$ if
$c_i=b$, and none if $c_i=a$. This explains how two consecutive `b`'s
can be harmless in an input word but fatal in the output. The kings
have left the original timelines and reappear in the copies.

### When Black can capture a king

**Lemma 4.** After the moves of Lemma 3, Black can capture a White king
if and only if the output starts with `b` or contains `bb`.

**Proof.** All Black attackers are knights. Among Black's boards, White
kings occur only on the successors of $D$ and on the new timelines.
White's historical boards cannot be targets of a Black move. At equal
turn number a knight has the following possible spatial displacements.

| Timeline distance | Absolute file and rank changes, in either order |
|---:|---|
| 0 | 1 and 2 |
| 1 | 0 and 2 |
| 2 | 0 and 1 |
| 3 or more | Impossible |

**On the successor of $D$.** The king is on b4 with no Black piece on
the same board. To its right the knight on $N[0]$ is one timeline away
on f4, and the knight on $N[1]$ is two timelines away on c5. Neither
attacks b4. Any knights on $F[r]$ there are too far away in rank.
To the left there are two empty boards separating this block from
the preceding one, or only padding or the edge of the position.

**On the new timelines.** The two empty boards before $F$ put every
knight in the original blocks out of range. Only knights on $F$ or on
copies of `b` boards can attack a king on a new timeline.

- **Same board.** From ranks 1 and 8 the knights on $F[r]$ can reach
  ranks 2, 3, 6 and 7. The kings on $N[i]$ are on ranks 4 and 5.
  On rank 3 the knights can reach files b, d, f and h, missing c3 and g3.
  On rank 6 they can reach files a, c, e and g, missing b6 and f6.
- **Two timelines apart.** The knights on $F[r]$ can reach only ranks
  1, 2, 7 and 8. The kings on $K[i,c_i]$ and $N[i]$ occupy ranks 3
  through 6.
- **Adjacent timelines.** A knight must change one spatial coordinate by
  two. Among possible king squares the four knights together reach exactly
  c3, g3, b6 and f6. These are the squares $K[i,b]$. They miss every
  $K[i,a]$ and $N[i]$.

Thus a capture is possible precisely between two adjacent `b` copies, or
from $F$ to a first `b` copy. These attacks count even on inactive
timelines. $\square$

### Equivalence and size

With equal counts of `a` and `b`, avoiding both forbidden patterns is
equivalent to membership in $(ab)^\ast$. Each `b` must immediately follow
a distinct `a`, and equality of the counts uses every `a` in such a pair.

If White has a legal action, its output is an interleaving by Lemma 3
and is alternating by Lemma 4. Conversely, given an alternating
interleaving, first play all the $M_0$ moves. For each successive letter,
play the next branching move of the word supplying that letter. Lemma 3
gives a playable sequence and a change of the Present. Lemma 4 gives royal
safety. White can submit.

A block for a word of length $m$ uses $m+5$ boards. For $k$ nonempty
words of total length $n$, the position therefore has $n+5k+1$ boards
before the optional padding board. Since $k\leq n$, the number of boards
is linear in $n$. Each board has constant-size contents and its timeline
coordinate takes $O(\log(n+2))$ bits. The entire encoding has
$O(n\log(n+2))$ bits and can be written in polynomial time.

Every constructed position is in check. Hence White is checkmated exactly
when the input has no alternating interleaving. This reduces the complement
of constrained shuffle to checkmate and proves coNP-hardness. Together
with membership in coNP, this proves the theorem. $\square$

## 5. Examples and scope

Each example begins with a complete [Branched 5DPGN](branched-5dpgn.md)
position. The comments name the layouts from section 3. To check a position,
give it to [`build/5dtools checkmate`](usage/tools.md) on standard input.
In the moves below, `>` denotes a jump to an endpoint and `>>` a jump that
creates a new timeline. The `x` marks a capture.

### White escapes for `aa`, `bb`

The two words can be interleaved as `abab`. The first block occupies
timelines $-7$ through $-1$ and the second occupies 0 through 6. The
board $F$ is on timeline 7.

```text
[Size "8x8"]
[Timeline "Odd"]
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/P1PPPPPP/PBPPPPPP/PPPPPPPP/PPPPPPPP:-7:1:w] {D}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/KPPPPPPP/PPPPPnPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:-6:1:w] {B[0,a]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPnPKPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:-5:1:w] {B[1,a]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPnP/PPPKPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:-4:1:w] {B[2,a]}
[8/8/8/8/1n6/8/8/8:-3:1:b] {G[3]}
[8/8/8/8/8/8/8/8:-2:1:b] {E}
[8/8/8/8/8/8/8/8:-1:1:b] {E}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/P1PPPPPP/PBPPPPPP/PPPPPPPP/PPPPPPPP:0:1:w] {D}
[PnPPPnPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPnPP/PPKPPPPP/PPPPPPPP/PPnPPPnP:1:1:w] {B[0,b]}
[PnPPPnPP/PPPPPPPP/PPPPPPPP/PPnPPPPP/PPPPPPPP/PPPPPPKP/PPPPPPPP/PPnPPPnP:2:1:w] {B[1,b]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPnP/PPPKPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:3:1:w] {B[2,a]}
[8/8/8/8/1n6/8/8/8:4:1:b] {G[3]}
[8/8/8/8/8/8/8/8:5:1:b] {E}
[8/8/8/8/8/8/8/8:6:1:b] {E}
[1n3n2/8/8/8/8/8/8/2n3n1:7:1:b] {F}
```

Here is a legal action. The first line advances both boards with layout
$D$. The next two lines create timelines 8 through 11 in the order
`a`, `b`, `a`, `b`.

```text
1. (-6T1)Ka5>(-7T1)b4 (1T1)Kc3>(0T1)b4
   (-5T1)Ke5>>x(-6T1)f4 (2T1)Kg3>>x(1T1)f4
   (-4T1)Kd4>>x(-5T1)c5 (3T1)Kd4>>x(2T1)c5
```

### White is checkmated for `bba`, `a`, `ba`

There are three occurrences of each letter. The only possible first `a`
comes from the one-letter word. Both remaining words start with `b`.

- Taking `b` from `bba` leaves `ba` and `ba`. Neither can supply the next `a`.
- Taking `b` from `ba` forces the next `a` to come from that same word.
  Only `bba` remains, forcing consecutive `b`'s.

Thus no interleaving works. For example, the second choice gives `ababba`
on timelines 12 through 17. The knight on $F[1]$ at g1 on timeline 15
can capture the king on $K[1,b]$ at g3 on timeline 16. Both timelines
are inactive.

```text
[Size "8x8"]
[Timeline "Odd"]
[8/8/8/8/8/8/8/8:-11:1:b] {E}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/P1PPPPPP/PBPPPPPP/PPPPPPPP/PPPPPPPP:-10:1:w] {D}
[PnPPPnPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPnPP/PPKPPPPP/PPPPPPPP/PPnPPPnP:-9:1:w] {B[0,b]}
[PnPPPnPP/PPPPPPPP/PPPPPPPP/PPnPPPPP/PPPPPPPP/PPPPPPKP/PPPPPPPP/PPnPPPnP:-8:1:w] {B[1,b]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPnP/PPPKPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:-7:1:w] {B[2,a]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PnPPPPPK/PPPPPPPP/PPPPPPPP/PPPPPPPP:-6:1:w] {B[3,a]}
[8/8/8/8/5n2/8/8/8:-5:1:b] {G[0]}
[8/8/8/8/8/8/8/8:-4:1:b] {E}
[8/8/8/8/8/8/8/8:-3:1:b] {E}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/P1PPPPPP/PBPPPPPP/PPPPPPPP/PPPPPPPP:-2:1:w] {D}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/KPPPPPPP/PPPPPnPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:-1:1:w] {B[0,a]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPnPKPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:0:1:w] {B[1,a]}
[8/8/8/6n1/8/8/8/8:1:1:b] {G[2]}
[8/8/8/8/8/8/8/8:2:1:b] {E}
[8/8/8/8/8/8/8/8:3:1:b] {E}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/P1PPPPPP/PBPPPPPP/PPPPPPPP/PPPPPPPP:4:1:w] {D}
[PnPPPnPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPnPP/PPKPPPPP/PPPPPPPP/PPnPPPnP:5:1:w] {B[0,b]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPnPKPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:6:1:w] {B[1,a]}
[PPPPPPPP/PPPPPPPP/PPPPPPPP/PPPPPPnP/PPPKPPPP/PPPPPPPP/PPPPPPPP/PPPPPPPP:7:1:w] {B[2,a]}
[8/8/8/8/1n6/8/8/8:8:1:b] {G[3]}
[8/8/8/8/8/8/8/8:9:1:b] {E}
[8/8/8/8/8/8/8/8:10:1:b] {E}
[1n3n2/8/8/8/8/8/8/2n3n1:11:1:b] {F}
```

### Scope

The construction uses custom positions, including pawns on the first
and last ranks and boards without Black kings. It leaves open the complexity
for positions reachable from the standard opening.

All playable boards in the reduction are at the Present, as in
[tesseract's linear-time case](#related-work). The reduction relies on
branching to record the order of the moves in the new timelines.
