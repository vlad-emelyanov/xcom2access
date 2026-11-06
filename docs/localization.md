# Localization — how the mod's own words reach the player in their language

The game is localized; the mod speaks on top of it. Two kinds of word reach a player, and the
whole design is about keeping them apart:

- **The game's words** — a cover type, a hit result, an ability name, a unit's name, an objective
  sentence, a status effect. These are read off the template, the screen or the state object that
  owns them (`X2CharacterTemplate.strCharacterName`, `X2AbilityTemplate.LocFriendlyName`,
  `class'UITacticalHUD_Countdown'.default.m_strReinforcementsTitle` …). They are never copied into
  a file of ours. Before adding a word, look for the game's first — the tutorial marker's "Move"
  turned out to be `StandardMove`'s own `LocFriendlyName`, and the lone Lost is simply the unit's
  name.
- **Our words** — what the game has nowhere: the tile cursor's compass, the scanner's category
  names, "Press again to move". These live on **one class, `X2AccessVocab`**, as `localized` vars,
  and in **`mods/X2AccessCompanion/Localization/X2AccessCompanion.<lang>`** under `[X2AccessVocab]`.

One spoken concept has one source. Native recipes first read the live screen. If its game-owned
label is empty, `Vocab::GameString` reads the same game's localized class default on the game
thread. It retries a missing class because some packages load on demand. Only if that also fails
does it say a generic mod label such as "Screen" or "button"; the specific game label is never
copied into our INT/RUS files. A wordless game state gets its own mod label instead.

## The contract

- ⛔ **One vocabulary class.** Every `localized` var the companion owns is declared on
  `X2AccessVocab` and nowhere else. A `localized` var declared on two classes and populated on one
  fails silently (`engine-notes.md`, the double-space tell); one class means one section in the
  file and one place to check. Readers use `class'X2AccessVocab'.default.<Key>`; the generator's
  `ChosenADGeneratorName` moved here from the scanner for exactly this reason.
- **The `.int` file is the reference.** Every key is in it, with a
  comment where the wording has a reason. A key missing from a language file reads as `""`, and
  every reader treats `""` as *say nothing* — so a missing key is a silent gap, not an English
  fallback. (The engine has no per-key fallback to INT for a mod package; the whole-file fallback
  is what happens when the language file is absent.) Translate against the `.int`, and after a
  live run in another language shape-count the speech ring: an English word inside a foreign line
  is the tell (CLAUDE.md, hard rules).
- **Tracked files are UTF-8; the engine reads UTF-16.** X2ModBuildCommon's `_ConvertLocalization`
  rewrites everything under `Localization/` to UTF-16 LE with a BOM in staging (verified: the
  deployed files start `FF FE`). Never commit a UTF-16 file and never hand-convert.
- ⛔ **A mod loc file cannot override a key that vanilla already ships.** A file named after a map
  package (`sm_ChosenBulwark_01.rus`) did nothing (tried 2026-09-17, ten files, restart, heard
  unchanged), and none of the 40 workshop mods shipping an `XComGame.int` redefines a vanilla key —
  only ADDING keys is evidenced. So a wrong game word (the "Chosen Sarcophagus" turrets) is fixed by
  choosing a different game word or, last, a word of ours, never by overriding.
- **A word that is a developer's, not a player's, may stay an English literal** in logs and
  `X2AccessTileProbe`'s dev-server responses. Invalid category and direction results can pass
  through the speech bridge, so they have INT/RUS keys even though normal controls cannot trigger them.

## Word order: vanilla's tags

A line with a number or a name in it is a **template** carrying the game's own expansion tags —
`<XGParam:IntValue0/>`, `<XGParam:IntValue1/>`, `<XGParam:IntValue2/>`, `<XGParam:StrValue0/>` — and
`X2AccessVocab.Fill1/Fill2/Fill3/FillS` expand it through `XGParamTag` and `XEXPAND.ExpandString`,
exactly as `UIArmory` and `SeqAct_ExpandLocalizedString` do. The translator moves the tag; the
code never concatenates a number onto a word. `Expand` writes every slot (unused ones cleared), so
a stale value from the game's own last expansion can never leak into a line of ours. A template
with no tags comes back unchanged.

Where a direction has to be DECLINED rather than inserted (cover: "с севера"), the key is per
direction — `FullCoverNorth` … `HalfCoverWest` — rather than a template over a compass word.
The Russian phrases use the game's "Высокое укрытие" / "Низкое укрытие" terminology from
`XLocalizedData.TargetHighCover` / `TargetLowCover`; the target readout reads those fields directly.
Bearings (`OffsetBearing` = "<N> tiles <direction>", the eight `Compass*` words, `Floors*` and the
bare `OffsetUpBare` / `OffsetDownBare`) are templates because the number is the variable part.

## Plurals: the rule vanilla does not have

Vanilla has 393 `Singular`/`Plural` key pairs chosen by `== 1` (an English split), abbreviations
("очк.", "дн."), hedges ("очко(а)") and accepted errors ("в течение 2 дней"). Ours:

- A counted noun is **three keys**, `<Name>_One`, `<Name>_Few`, `<Name>_Many`, each a template over
  `IntValue0`; `X2AccessVocab.Count(N, One, Few, Many)` picks and fills.
- **`PluralRule`** — one localized key per language file, not per word — selects the rule. `""` or
  `"english"`: One for exactly 1, Many otherwise. `"slavic"`: the last-two-digits rule (1, 21, 31
  → One; 2-4, 22-24 → Few; 5-20, 25-30 and every 11-14 → Many). English cannot use the Slavic
  rule — "21 tile" — which is why the rule is a key and not a heuristic on whether Few is filled.
- **Fallbacks**: an empty form falls to Many; an empty Many falls to One. A half-filled file still
  speaks, wrongly inflected rather than silently.
- Native `Vocab::CountForm` uses the same `PluralRule` loaded from the CDO. Number phrases use
  `{0}` and `{1}` in the native word table; translators may move the placeholders.

## Native

`Vocab::LoadFromGame` reads the same values off the `X2AccessVocab` CDO by property name on the
game tick, caches the strings and never retains the CDO pointer. `Vocab::Word` resolves the cache
without reading engine memory, including from UI callbacks. `src/vocab_words.inc` is the list of
native property names. `Vocab::Word` stores a key only: before the CDO loads or when a key is
missing it resolves to empty, and missing loaded keys are logged. No compiled English text can
enter speech through it. Startup success is spoken after the vocabulary loads. If SDK or hook
initialization fails before localization is accessible, the failure is logged rather than spoken.
The missing-companion warning uses the game's `Object.Localize` lookup on our INT/RUS key at the
main menu; if the package's localization is unavailable too, that failure is logged. The Graph
kernel remains STL-only.

Run `python tools/check_localization.py` after changing any word. It checks that the class, INT,
RUS, and native word index agree, that keys are unique, and that Russian templates retain every
placeholder. The installed game's `XComGame.int/.rus` were checked for exact matching terms;
screen and template fields are preferred at runtime.

## The speech normaliser

Every line on its way to the screen reader passes through ONE filter, `SpeechNormalise::Normalise`
(`src/speech_normalise.cpp`, called from `TTS::Speak`; STL-only, unit-tested in
`tests/graph/SpeechNormaliseTests.cpp`). **Any later rule of the kind "a reader mishandles what the game
prints" goes there, never into a producer.** The text-entry echo is the one bypass
(`Narrator::Say(..., verbatim)` / `TTS::SpeakVerbatim`): what a player typed is read as typed. It only
changes letter case and replaces tokens, so the `AppendPhrase` terminator rules are untouched; the one
punctuation it removes is the dot inside an expanded short rank.

- **Short ranks** become the full rank at the same index: `X2AccessRanks.DescribeRanks` pairs
  `ShortNames` with `RankNames` for `X2ExperienceConfig` and every soldier class template, native loads
  it once on the game thread (never while a movie plays, it localizes). A short name that is two full
  ranks across classes is logged loud and not expanded; so is one without a `.` or `-` (an ordinary
  word). A full rank already said next to the expansion collapses ("Squaddie Sq." is "Squaddie").
- **All-caps words** (two or more letters, Latin or Cyrillic, no digits) become TITLE case: every
  word's first letter capital, the rest lower ("NEW MEXICO" is "New Mexico", "+ ADD SOLDIER" is
  "+ Add Soldier", "XCOM HEADQUARTERS" is "X-Com Headquarters"). The words a reader should still spell are `SpeechAcronyms` on
  `X2AccessVocab` (INT and RUS each their own list); XCOM in any case is `SpeechXcomWord` ("X-Com" in
  English; the Russian game writes XCOM in Latin, so RUS keeps it). Until the vocabulary has loaded,
  lines pass unchanged: a missing list never changes speech.
- **A dotted abbreviation** of single capitals ("U.S.", "U.K.") followed by a space and a lower-case word
  gets its `", "` back ("Eastern U.S., button"): `AppendPhrase` read the abbreviation's last dot as a
  terminator and joined the next phrase with a space only. `AppendPhrase` itself is unchanged; the fix is
  one pass in the normaliser.

## Status

| Surface | Vocabulary | Heard live |
|---|---|---|
| Tile cursor, object scanner and tactical narration | game fields + `X2AccessVocab`, INT + RUS | pending |
| Strategy, Avenger and legacy listener words | game fields + `X2AccessVocab`, INT + RUS | pending |
| Native recipes, objectives, status and input words | `Vocab::Word` from the same CDO, INT + RUS | pending |

The live test list is `next-steps.md`, NS-063 (Localization hearing pass).
