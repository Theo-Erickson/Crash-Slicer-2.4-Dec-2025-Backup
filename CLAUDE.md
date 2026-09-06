@AGENTS.md

---

# Crash Slicer

A fork of OrcaSlicer adding user-controlled tilted-planar (3-axis non-planar)
slicing, targeting a stock Bambu Lab P1S.

## What this fork is doing

The part stays fixed to the bed. The toolpath planes tilt. A model is split into
stacked sections, each sliced with planar layers whose plane is tilted relative
to Z, at constant layer height. Collision avoidance is by angle limit only, not
geometric simulation.

Upstream: https://github.com/OrcaSlicer/OrcaSlicer

## Read these before working

Or run `/pickup`, which does the session start sequence.

- `docs/crash-slicer/PROTOCOL.md` — how the chat/code loop works, and the
  journal entry format. Read once, then it stays out of your way.
- `docs/crash-slicer/DESIGN.md` — closed decisions and the codebase map. Read
  the map in section 3 before searching the tree: it lists paths and symbol
  names that were expensive to find, and it exists to save you that search.
- `docs/crash-slicer/JOURNAL.md` — previous sessions, newest first. Read at
  least the top entry.
- `docs/crash-slicer/TESTS.md` — validation procedures and expected outcomes.
- `docs/crash-slicer/handoffs/` — task briefs. Read the one named for this
  session.

## Decisions that are closed

Do not reopen these without checking with Theo first. Each has a rationale in
DESIGN.md. If work produces evidence one is wrong, that is a journal entry with
a decision request, not a change of direction.

1. **Shear, not rotation.** The transform is
   `z' = z + tan(theta) * (x*cos(phi) + y*sin(phi))`.
2. **Pre-transform the mesh, slice normally, transform toolpaths on emission.**
   Do not modify `TriangleMeshSlicer` or the plane-intersection code.
3. **`ContourZ.cpp` is the template** for the toolpath transform step. Read it
   before writing anything. The mechanism it uses (per-point Z offsets on a
   `Polyline3`, consumed by the `z_contoured` branch in `GCode.cpp`) is the
   mechanism this feature uses too.
4. **The displacement field is pluggable.** Shear is one function. Conical and
   surface-fitted fields come later through the same pipeline step. Do not
   hardcode shear into the step's structure.
5. **The bottom section is locked to 0 degrees.** Bed adhesion is
   non-negotiable on a fixed bed.

## Working style (crash-slicer)

- Surgical, minimal diffs over full file regeneration.
- Preserve existing comments when editing. Write real comments in new code.
- No em dashes or en dashes in prose or comments. Use colons or commas.
- This is a large unfamiliar C++ codebase. If a task feels vague, say so and ask
  rather than guessing at scope.

## Ending a session

Append a journal entry to the top of `docs/crash-slicer/JOURNAL.md` per the
format documented there, and commit it separately with message
`journal: <short title>`.