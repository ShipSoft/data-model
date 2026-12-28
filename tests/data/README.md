# Backward-compatibility reference data

This directory holds the on-disk compatibility contract of the SHiP data
model. Two independent safety nets are exercised by ctest (part of
`pixi run test` and CI):

1. **Compat read tests** (`compat_read_<version>`): every reference file
   must be readable with the *current* library, materialized into the
   current structs, with all values matching the canonical recipe. Members
   that did not exist in the writing version must read back with their
   documented default. ROOT RNTuple does not guarantee that on its own: it
   reuses the elements of a vector it reads into without constructing them
   again, and does not construct the elements of a class it considers
   trivially constructible (`SimParticle`). Such a member therefore needs a
   read rule in `include/SHiP/LinkDef.h`, scoped to the checksums of the
   older layouts, that sets it (see `weight`). The compat reads load every
   entry into vectors whose elements already hold a non-default `weight`,
   so a missing rule for it fails the test.
2. **Schema snapshot** (`schema_snapshot`): `schema_snapshot.txt` is a text
   dump of the persistent schema (TClass layout of every dictionary class +
   the RNTuple field tree). CI fails on *any* schema change — even a
   backward-compatible one — until the snapshot is deliberately regenerated
   in the same PR, so every schema change is a conscious, reviewable
   decision.

## Files

- `reference_v<X.Y.Z>.root` — frozen forever, **never modified or
  regenerated**. Written at release time by `scripts/release.sh` from
  exactly the tagged code with the ROOT version pinned in `pixi.lock` at
  that moment, so it captures both the schema and the writing ROOT.
  Exception: the files for v0.1.0–v0.4.0 predate this suite and were
  backfilled with `scripts/backfill_reference_files.sh` — they were written
  by each tag's *headers* (defining the on-disk schema) but by ROOT 6.40.02,
  not the historical ROOT versions.
- `reference_head.root` — tracks `main`; asserts "current code reads the
  current schema". Regenerated in the same PR as any event-model change.
- `reco_fixture_v<X.Y.Z>.root` (from v0.5.0) — frozen like the release
  files, see [Reconstruction fixture](#reconstruction-fixture).
- `calo_fixture_v<X.Y.Z>.root` (from v0.6.0) — frozen like the release
  files, see [CaloHit fixture](#calohit-fixture).
- `schema_snapshot.txt` — committed schema dump, see above.

Each reference file is an RNTuple named `events` with 2 entries and
top-level fields `event_header` (v0.4.0+), `mcParticles`, `simHits`,
`simParticles`, `recParticles`, `simResult`.

### Reconstruction fixture

The reference files don't contain `TrackFitResult` or any detector wrapper,
so nothing in them reads those classes back. `reco_fixture_v<X.Y.Z>.root`
covers them for each release from v0.5.0 (camelCase), v0.6.0 (snake_case)
and v0.7.0 (per-state times) on. Each holds two RNTuples with 2 entries each:
`trackfits`, with a `trackFitResults` field, and `wrappers`, with a
`ubtHits` field (`UBTHit` stands in for all five wrappers, which share one
shape). `tests/write_reco_fixture.cpp` wrote the v0.5.0 to v0.7.0 fixtures
against their tags' headers through `scripts/backfill_reference_files.sh`;
`scripts/release.sh` writes the fixture of each later release. They are
frozen like the reference files, and the tests find them with a glob.
`compat_read_reco_trackfits_<version>` and
`compat_read_reco_wrappers_<version>` read one RNTuple each, so a failure in
one class cannot hide the result for the other. The v0.5.0 wrappers test
reads `rec_hit` through the `recHit` rule in `LinkDef.h`; the later ones
read it directly.

The test passes the fixture's version to the reader, which masks the members
the writing release did not have. The v0.5.0 and v0.6.0 fixtures only show
that the `*_t` vectors added in v0.7.0 read back empty, and that
`TrackFitResult::time` reads back as 0 (its meaning changed in v0.7.0, so
read rules in `LinkDef.h` for both older layouts reset it instead of reading
it). The
round-trip tests `roundtrip_reco_trackfits` and `roundtrip_reco_wrappers`
check them with values: `write_reco_current` writes the recipe with the
current build to `build/tests/reco_current.root` (not committed), and the
same reader reads it back with nothing masked.

Since v0.5.0 every persistent class carries an explicit version, declared in
`include/SHiP/LinkDef.h` as `options=version(N)`. Versions give the I/O
customization rules a linear history, and ROOT before 6.42 misapplied the
rules to unversioned classes ([root-project/root#23146]). Bump the version
together with any layout change; the `schema_snapshot` test records
versions, so forgetting is visible in the diff. Numbering starts at 2, because rootcling already emits 1
for classes without `ClassDef` and `TClass` reports that back as -1. Files
from v0.1.0–v0.4.0 were written by unversioned classes. v0.5.0 shipped the
camelCase layout as version 2, and `MCParticle` as version 3 because it
gained `mothers` in that release. The snake_case layout is version 3 for
every class with a renamed member, and version 4 for `MCParticle`.
`EventHeader` and `SimResult` had no member renamed and stay at version 2.
`CaloHit` is version 4 since it gained `channel`, `n_photoelectrons` and
`adc` after v0.6.0. Adding `weight` made `MCParticle` version 5 and
`SimParticle` version 4. `TrackFitResult` is version 4 since it gained
per-state times (`input_measurements_t`, `fitted_measurements_t`,
`residuals_t`) after v0.6.0, when `time` was also redefined as the smoothed
time at the reference surface; read rules reset `time` to 0 in older files.

[root-project/root#23146]: https://github.com/root-project/root/issues/23146

### CaloHit fixture

`calo_fixture_v<X.Y.Z>.root` holds one RNTuple, `calo`, with 2 entries of a
`caloHits` field. In `calo_fixture_v0.6.0.root`, `CaloHit` has its v0.6.0
layout, which is `rec_hit` alone. `tests/write_calo_fixture.cpp` wrote the
v0.6.0 and v0.7.0 fixtures against their tags' headers through
`scripts/backfill_reference_files.sh`; `scripts/release.sh` writes the
fixture of each later release. They are frozen like the reference files.
`compat_read_calo_<version>` reads each with `test_read_reco_fixture`. The
CaloHit fixture is a file of its own rather than a third RNTuple in the
reconstruction fixture, so that it could be frozen without rewriting that
fixture.

The members added after v0.6.0 are not in the v0.6.0 file and must read back
at the defaults of a fresh `CaloHit` (`channel` -1, the others 0). RNTuple reads a
member missing on disk as zero, not as its default member initialiser, so a
read rule in `LinkDef.h` sets them for the v0.6.0 layout; without it,
`channel` would read back as 0. The recipe in `reference_values.hpp` gives
them values (`channel = 300 + 11*i + offset`, `n_photoelectrons = 12.5 + i +
offset`, `adc = 400 + 25*i + offset`; `rec_hit` comes from
`makeSimHits(offset + 4)`), which the reader masks for the v0.6.0 file and
checks in the later ones. The
`rntuple_io` and `ttree_io` round trips check them with values.

## When a compat test fails in your PR

- `schema_snapshot` fails, `compat_read_*` pass: you changed the persistent
  schema in a backward-compatible way (e.g. added a member). If intentional,
  run and commit in the same PR:

  ```sh
  pixi run update-schema-snapshot
  pixi run update-reference-head
  ```

  This is at least a **minor** version bump.
- `compat_read_v*` fails: your change breaks reading of existing files
  (e.g. renaming a member silently drops its on-disk values — RNTuple
  matches members by name). Either make the change compatible (e.g. an
  [I/O customization rule](https://root.cern/doc/master/md_tree_2ntuple_2doc_2SchemaEvolution.html)
  mapping the old name), or accept it as a **breaking change**: mark the
  commit `!`/`BREAKING CHANGE` (major version bump) and adjust the
  expectations in `tests/test_read_reference.cpp` (masking table) — never by
  editing the frozen files.
- `compat_read_head` fails but frozen versions pass: the current schema and
  `reference_head.root` are out of sync — run `pixi run
  update-reference-head` (plus the snapshot) in this PR.

## Field renames and ROOT versions

The snake_case field renames are covered by I/O customization rules in
`include/SHiP/LinkDef.h`. They are written and tested for RNTuple only, the
only supported format for SHiP data; do not read files through TTree. They
need ROOT 6.42 or later ([root-project/root#23196]), which is why `pixi.toml`
requires it. ROOT 6.40
applied them only to data written by versioned classes, and only when the
reader had opened the file through `TFile` first; opening an RNTuple by path
aborted on an internal assertion in `RFieldMeta.cxx`. The readers in
`test_read_reference.cpp` and `test_read_reco_fixture.cpp` open files by
path, as consumers do, so the suite covers that case.

The wrappers' `recHit` → `rec_hit` rename is mapped through an object-typed
rule source (`SHiP::RecHit recHit`). ROOT 6.42 applies it correctly on the
RNTuple path, so digitised files from Shannon 0.3 or earlier, which carry
wrapper data, read back with their `rec_hit` values. The same rule
double-freed in ROOT 6.40 on the TTree path and still reads a wrong value
through TTree with ROOT 6.42, which is one reason TTree is not supported.
`compat_read_reco_wrappers_v0.5.0` reads `UBTHit` through the rule and
compares every `rec_hit` member.

[root-project/root#23196]: https://github.com/root-project/root/pull/23196

## Value recipe

Expected values are defined in `tests/reference_values.hpp` and are part of
the contract (a future non-C++ reader can check against the same formulas).
For members that existed at v0.1.0 they equal the `SHiP::test::make*`
generators in `tests/test_utils.hpp`; members added later have their own
formulas there (e.g. `SimHit::geometry_node_id = 900 + 7*i + offset`,
`MCParticle::mothers = {}` for `i == 0` and `{i - 1, (i + 1) % 3}` otherwise
— its entries are indices into this same 3-element collection, so unlike the
other members they carry no `offset`; the recipe encodes the documented
invariant, namely that `mothers[0]` equals `mother_id` and that an entry
without a mother has an empty list rather than a `-1` in it —
`RecParticle::hits` filled from `makeSimHits(offset + 2)`,
`MCParticle::weight = 0.5 + 0.25*i + offset` and
`SimParticle::weight = 0.125 + 0.5*i + offset`). Per entry
`e` (0-based): field offsets are `e` for the top-level collections and
`e + 5` inside `simResult`; each collection has 3 elements. A reference file
written by version V contains values for exactly the members existing in V;
newer members read back with their default (set by a read rule where
needed, see above) and are masked accordingly in `test_read_reference.cpp`.

The mother-index invariants the `MCParticle` recipe encodes are machine-checked
rather than merely asserted here: `SHiP::mothers_are_consistent` (declared beside
the struct in `include/SHiP/MCParticle.hpp`) is exercised against both recipes
by the `mc_mothers` test and against every file this suite reads, so a future
recipe change cannot quietly contradict them.
