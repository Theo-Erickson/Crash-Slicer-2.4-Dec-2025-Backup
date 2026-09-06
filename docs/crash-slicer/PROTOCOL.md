# Chat / Code Loop Protocol

The contract both sides follow. This file is copied into the repo at
`docs/<project>/PROTOCOL.md` and referenced from `CLAUDE.md`, so the chat session
and the Claude Code session read the same text rather than two drifting
paraphrases.

---

## Why this exists

A Claude chat session and a Claude Code session working the same repo have no
shared memory. Chat holds the design conversation. Claude Code holds the build.
Neither can see the other's work. These documents are the only channel between
them, so anything not written down is lost at the end of the session that knew it.

---

## The documents, by lifetime

| File | Lifetime | Written by | Read by |
|---|---|---|---|
| `CLAUDE.md` | permanent | either, rarely | Claude Code, automatically, every session |
| `docs/<project>/DESIGN.md` | permanent | chat | both |
| `docs/<project>/PROTOCOL.md` | permanent | this file | both |
| `docs/<project>/JOURNAL.md` | per session | Claude Code | both |
| `docs/<project>/handoffs/HANDOFF_*.md` | per task | chat | Claude Code |

Lifetime, not direction, is the organising principle. A single file trying to
serve both directions becomes an append-only log that neither side reads to the
end.

---

## Journal entry format

Append to the **top** of `JOURNAL.md`, below its header block. Newest first, so a
truncated read still gets current state.

```
## YYYY-MM-DD · <short title>

**Did:** two or three lines, outcomes not steps.
**Surprised by:** anything that did not match DESIGN.md, or nothing.
**Actions taken beyond the brief:** anything done that was not asked for, or none.
**Decision needed:** the choice this session forced, both options, and a
recommendation.
```

Under roughly 200 words. These get pasted into chat, and chat context is finite.

### The two fields that carry the weight

**Decision needed** is not optional. A session that ends without one has not been
handed back, it has just stopped. If the work genuinely raised no decision, say so
explicitly and name the next obvious task instead. Do not manufacture one to fill
the field.

**Actions taken beyond the brief** exists to catch scope drift early. On a large
unfamiliar codebase that risk is real, and it is much cheaper to catch in a
two-line note than three sessions later. Unrequested work is not automatically
wrong; it just has to be visible.

### What stays out

Git already records diffs, file contents, and which files changed. Do not restate
them. The journal carries only what git cannot: dead ends, surprises, things that
were harder than expected, and open questions.

---

## Handoff briefs

Written by chat, consumed by Claude Code, then left in the repo as a record.

Two rules make a brief work on a large codebase:

1. **Narrow scope.** "Add feature X" sends an agent wandering. Name the files,
   and where one exists, name the template to copy.
2. **Name the return payload.** The brief ends by stating exactly what to report
   back on. The journal entry then mostly writes itself, and the chat session
   knows what it is looking at when it arrives.

---

## Session start, in Claude Code

1. `CLAUDE.md` loads automatically.
2. Read the top entry of `JOURNAL.md`. That is current state.
3. Read the relevant parts of `DESIGN.md`, especially any codebase map, before
   searching the tree. The map exists to save that search.
4. Read the handoff brief if one was named.

`/pickup` does steps 2 to 4.

## Session end, in Claude Code

1. Append a journal entry in the format above.
2. Commit it separately from code, message `journal: <short title>`.

`/handback` does both, then prints the entry for pasting into chat.

---

## Closed decisions

`DESIGN.md` lists decisions that are settled. Do not reopen them mid-session.

If work produces evidence that a closed decision was wrong, that is a
**Surprised by** plus a **Decision needed**, not a unilateral change of
direction. The rationale in `DESIGN.md` records why the alternatives lost, and
re-losing those arguments is expensive.

When chat amends a closed decision, it edits `DESIGN.md` and says so.

---

## Honest limits

Chat cannot read the repo. The return path is a manual paste unless a source
control connector is wired up. Neither side should claim to have read a file that
was not put in front of it.
