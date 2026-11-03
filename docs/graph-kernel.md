# The Graph a11y kernel — sheets, and why a table is not a list

`src/Graph/` is the engine-neutral navigation core (Factorio Access → … → RTAccess → CyberAccess
lineage), STL-only by contract. `CLAUDE.md` carries the contract and the two rules a host must obey;
this file is the design behind `GraphSheet`, kept out of the rulebook because it explains a
mechanism rather than forbidding a mistake.

## Sheets

The rule as `CLAUDE.md` states it, with the mechanism that makes it work:

  - ⛔ **A TABLE IS NOT A LIST, and the kernel has a `GraphSheet` for the
    difference** (host vocabulary lifted into a `SheetConfig` so it lives inside
    the kernel rather than beside it). A list row flattens into a sentence losing
    nothing. A table row is several facts under headings drawn ONCE at the top,
    and speech has three problems a sighted reader does not: a cell read alone is
    a value with no idea what it means; reading the whole row every time makes
    every arrow press a paragraph on a twenty-soldier roster; and focus snapping
    back to the first cell makes a COLUMN impossible to read down. The sheet
    answers all three with graph primitives and no announcer changes — the column
    header is the **Left/Right edge label**, the row name is the **Up/Down edge
    label** into a non-primary cell, and the whole-row readout is the **primary's
    own extra announcement parts**, so column 0 IS the flat list and the cells to
    its right are the same facts made addressable. Two fields carry it:
    `NodeVtable::Column` plus `KeyGraph::SlideToColumn`, which restores your
    column after a NON-directional jump (a row vanishing under you — ordinary
    arrow moves never consult it), and `NodeVtable::LandGroup`, the general
    row-vanish rule: land on the nearest survivor of the SAME group, never on a
    header or a lead line. Sparse rows are first-class — a null cell keeps its
    column NUMBER while being unlandable, which is what lets Up/Down match columns
    across ragged rows. **Reach for a sheet whenever a screen draws column
    headings.**

## Enter on a label

`KeyGraph::MoveToFirstActivatable` (called from `Recipes::OnActivate` when `Activate()` finds no
handler). A briefing is labels, and its buttons sit on a later Tab stop that a blind player has no
way to know exists, so Enter on a label moves focus, NEVER activates, to the first node that has an
`OnActivate`: the following stops in order, wrapping, the focused node's own stop last, the first
activatable node of a stop in render order (not the stop's remembered landing, so a player is
pointed at a button and not at wherever they last stood). The node is announced normally and the
player presses again. A greyed-out button counts too: a node that declares an `Enabled`-kind announcement is a
candidate even with no handler, so the player hears it is disabled; and Enter on such a node, or
on any candidate, stays where it is. No node with a handler anywhere keeps the old silence. Ambient recipes (`Recipe::ambient`, the
tactical HUD layers) are exempt: their stops hold labels by design, and Enter jumping from
Soldier to Abilities would be a surprise, not a pointer. Both input modes: Enter and pad A reach
the same `OnActivate`.

## AppendPhrase

The rule as `CLAUDE.md` states it — never join two spoken phrases with a bare `", "` — and why the
function is shaped the way it is. The GAME ends plenty of its own strings with `.`, `!`, `?`, `:`
or `;`, and blind joining voiced doubled full stops at the player. `X2Access::Graph::AppendPhrase`
tests the tail of the ACCUMULATED line, never the incoming part: the separator goes BETWEEN them,
so it is the left-hand side that decides whether one is wanted at all, and a reimplementation
testing the part instead is a different function wearing this one's name. A line already ending in
one of `kPhraseTerminators` (that five-character set, no more and no fewer) takes a plain space;
everything else takes the separator — `", "` to build a phrase list, `". "` to build the sentence
sequences the dropship briefing and the tutorial modal are made of. Both of `GraphAnnouncer`'s
join sites route through it, so recipes inherit it. A surface that composes speech outside a
recipe owes the same call — the ant farm is narrate-only and had to be given it by hand — and the
companion mirrors the same set in `X2AccessHelper.AppendJoined`. Four kernel tests pin it.
