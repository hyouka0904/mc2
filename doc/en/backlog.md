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

Next number: F18

### F17 Export weapon effects to outside tools to edit or replace them (XL)

- Source: 2026-12-27, the user: "I want to export to outside tools, edit and import back, or make a new one in an outside tool to replace the original."
- Goal: mod authors change the look and motion of weapon and explosion effects, or make new ones in outside effect tools to replace the originals. Today only effect textures and laser beam colour and width can change (tested and working); the effects themselves (`data/effects/mc2.fx`, every effect in one binary file) cannot be edited, and changing a laser replaces the whole `object2.pak`.
- Scope:
  - Unpack and repack the effect library: `mc2.fx` exports as one folder per effect (readable text settings with particle kinds, counts, lifetimes, speeds, size and colour curves; textures as PNG; models inside an effect as glTF) and packs back after editing; unchanged it packs back equal to the original.
  - A mod holds only the effects it changes: the game replaces single effects by name on load, without replacing the whole `mc2.fx`; beam settings of lasers and bullets can also be replaced per weapon, without replacing the whole `object2.pak`.
  - New effects from outside tools: import image sequences (sprite sheets or numbered PNGs from EmberGen, Blender, Houdini, After Effects, Photoshop) as playing effect cards; assign them to a weapon's firing, flight, hit or miss effect (`effects.csv`).
  - Curve parameters export as CSV / text for spreadsheets or text editors.
  - Mod Studio gains an effect preview (play, pause, background) that shows changes at once.
  - Not: a full particle editor (node graph) in Mod Studio; reading Unreal, Unity or PopcornFX project files directly.
- Depends on: none; reuses the picture import of the mod tools (`mk_image`).
- Acceptance:
  - `mc2.fx` unpacked and repacked equals the original byte for byte.
  - Changing one explosion's colour curve and particle count: the mod holds only that effect, and only it changes in the game.
  - An explosion image sequence from EmberGen or Blender replaces a hit effect and plays correctly in the game.
  - A mod that changes only the medium laser and one that changes only the PPC work together.
- Tests: `unit_modkit` gains fx read/write round trips; an e2e test "bot attacks the hangar, camera moves there, compare screenshots with and without the mod" (the flow done by hand on 2026-12-27); a Mod Studio preview screenshot test; a real-machine check that the preview matches the game.
- Open questions: none. Decided (2026-12-27): image-sequence import first (nearly every effect program can write one); importing Effekseer's format is for later, not part of this task.
