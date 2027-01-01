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

### F18 Pictures for the interface drawn by code (L)

- Source: 2027-01-01, "much of the UI is drawn by the program now; is there an interface for art to come later, replaced by me or by a mod?"
- Goal: whoever makes art (the project or a modder) replaces the new panels, buttons, cards, bars and icons with files, without touching C++
- Scope: one table of named elements with their default colours; an optional picture `data/art/ui/<element>.tga`, cut in nine so that it fits any size, at any resolution; optional colours and margins in `data/art/ui/<element>.fit`; families (one picture for every panel or button); every screen the project added uses it. Not: the art itself, the original game's own code-drawn parts (health bars, unit info), moving or resizing things
- Depends on: none
- Acceptance:
  - Without files every screen is pixel for pixel as before
  - A picture in the game folder or in a mod shows in its place; two mods can each bring some elements
  - The elements are listed in the modding page, and a test fails when the list and the code differ
- Tests: unit test of the cutting, a flow and a screenshot with a test mod, comparison of old and new captures
- Open questions: none
