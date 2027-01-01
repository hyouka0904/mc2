# Feature requests

[中文版](../zh-TW/backlog.md) ｜ [Development guide](DEVELOPMENT.md)

User reports that ask for a **new feature** are first written here as deliverable tasks and are not done together with bug fixes or changes to existing features. Work on a task starts only when the user picks it. When it is done the whole entry is deleted, with no record left here; the commit subject carries its number (for example `feat(lobby): ... (F3)`), so `git log --grep F3` finds it. Numbers are never reused.

- Bug fixes and changes to existing features are handled as usual, not written here.
- When unsure whether something is a new feature or a change, ask the user.
- Large features that belong to the roadmap go in [the roadmap](roadmap.md); this file holds the scattered requests.

Sizes as in the roadmap: **S** ≈ under half a day, **M** ≈ 1–2 days, **L** ≈ 3–5 days, **XL** ≈ a week or more, or high risk.

## Task format

```markdown
### F<number> <title> (size)

- Source: <date>, the user's words or a summary
- Goal: <what it solves, for whom>
- Scope: <what to do>; not: <what is explicitly left out>
- Depends on: <earlier tasks or none>
- Acceptance:
  - <results that can be tested or seen>
- Tests: <automated tests to add, flows or LAN tests to run, real-machine steps>
- Open questions: <decisions for the user, or "none">
```

## Open

Next number: F19

None.
