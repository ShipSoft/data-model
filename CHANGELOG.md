# Changelog

All notable changes to this project will be documented in this file.

## [0.7.0] - 2026-12-17

### Features

- Add the SiPM channel and its signal to CaloHit
- Add job provenance records and their RNTuple I/O
- Add a per-particle weight to MCParticle and SimParticle
- [**breaking**] Store track fit times per state
  TrackFitResult::time is now the smoothed time at the reference surface. Files written by v0.6.0 or earlier read it back as 0.

### Bug fixes

- Match the Linux EventHeader checksum on macOS
- *(tests)* Keep the dictionary linked on macOS
- *(pixi)* Diff clang-tidy-diff against the merge base
- *(io)* Commit the provenance RNTuples explicitly
- *(io)* Read older provenance schemas and guard against partial writes
- *(io)* Check each provenance schema version and the final file write
- Read detector hits written with data-model 0.5 or earlier

### Refactor

- Apply clang-tidy's mechanical fixes
- Format the provenance timestamp with std::format again
- [**breaking**] Drop the ship namespace alias and the old CMake target names
  `ship::` no longer resolves; use `SHiP::`. Defining SHIP_NO_DEPRECATED_NAMESPACE_ALIAS has no effect. The CMake targets SHiP::SHiPDataModel and SHiP::SHiPUnits are gone; link SHiP::DataModel and SHiP::Units.

### Documentation

- *(readme)* Require ROOT 6.40 built with C++23
- Link documentation site from README
- Describe the provenance layout and the move to RNTuple attributes
- Check event counts of each input before merging
- Add a Codecov badge to the README
- *(tests)* Describe read rules, new versions and weight recipes

### Testing

- Add a frozen v0.6.0 fixture for CaloHit
- Read the compat files by path now that ROOT 6.42 is required
- Drop the TTree round-trip test

### Miscellaneous

- Build and test on linux-aarch64
- Open automated PRs as ship's mate
- Fail pull requests on new clang-tidy findings
- Sync shared configs
- Update pixi lock file
- Measure test coverage and upload it to Codecov
- Move pixi lock updates to Renovate

### Build

- Resolve SHiP packages from ship-experiment/stable
- Lock ROOT 6.42 and drop the compat-read WILL_FAIL marks
- Require LLVM 20 for the clang-tidy-diff task
- Require ROOT 6.42 in the installed package config
## [0.6.0] - 2026-10-13

### Bug fixes

- *(release)* Tag the release only after it lands on main
- Keep files written before the field renames readable
- Stop reads of camelCase detector-wrapper data with a Fatal error
- *(tests)* Strip -/! LinkDef suffixes when extracting class names
- *(build)* Put the pstl include directory on the dictionary target

### Refactor

- [**breaking**] Use snake_case for data-model field names
  struct member fields and QuantityView accessor functions are renamed from lowerCamelCase to snake_case (e.g. detectorId -> detector_id, energyDeposit -> energy_deposit, ipPV -> ip_pv, setIpPV -> set_ip_pv). Downstream code and persisted ROOT branch names must be updated accordingly.
- [**breaking**] Use snake_case for the free functions in the public headers
  quantityOf -> quantity_of, vecOf -> vec_of, fromSimHit -> from_sim_hit, fromSimParticle -> from_sim_particle, mothersAreConsistent -> mothers_are_consistent, mothersArePopulated -> mothers_are_populated.
- *(tests)* Derive dictionary classes without hardcoding the namespace
- [**breaking**] Put the unit vocabulary in the SHiP namespace
  `ship`, `ship::units` and `ship::view` are now `SHiP`, `SHiP::units` and `SHiP::view`. A `namespace ship = SHiP;` alias in SHiP/Units.hpp keeps existing uses compiling until 0.7.0; define SHIP_NO_DEPRECATED_NAMESPACE_ALIAS to opt out. The CMake targets SHiP::SHiPDataModel and SHiP::SHiPUnits are now SHiP::DataModel and SHiP::Units, with the old names kept as forwarding imported targets until 0.7.0.

### Documentation

- Say which rename rules the compat suite can actually check

### Testing

- Add a frozen v0.5.0 fixture for TrackFitResult and the wrappers
- Cover SimHit::geometry_node_id in round-trip tests
- Compile every public header standalone
- Mark the pre-v0.5.0 compat reads as expected failures
- Keep the reference recipe compiling against camelCase tags

### Miscellaneous

- Update pixi lock file
- Enforce the header naming convention with clang-tidy
## [0.5.0] - 2026-09-29

### Features

- Give all persistent classes an explicit class version
- Record all mothers of an MCParticle
- Check the MCParticle mother-index invariants

### Bug fixes

- *(release)* Roll back on any failure, fail on unbumpable versions
- Let a failed git diff fail the clang-tidy-diff task
- *(tests)* Keep the mothers recipe within its own collection

### Refactor

- *(tests)* Compare via operator== in test::check

### Documentation

- Adopt AI policy
- Document the backward-compatibility policy
- Describe what the clang-tidy gate actually does, and fix the local check

### Testing

- Add version-agnostic reference-file writer
- Freeze reference files for v0.1.0-v0.4.0 and main
- Read frozen reference files with the current model
- Gate schema changes behind a committed snapshot
- Open reference files through TFile before attaching the reader

### Miscellaneous

- Grant config-sync job explicit permissions
- Treat ROOT files as binary in git
- Sync shared configs
- Update pixi lock file
- Gate merges on uniform aggregator checks
- Check C++ against the Core Guidelines with clang-tidy

### Build

- Export C++ standard requirement from installed targets
- Pin BUILD_TESTING=ON in the configure task
- Freeze compatibility artefacts when cutting a release
## [0.4.0] - 2026-08-12

### Features

- Add geometryNodeId to SimHit structure
- *(data-model)* Add EventHeader for per-event weight and provenance (#17)

### Bug fixes

- Add mp-units to package host dependencies

### Miscellaneous

- Update pixi lock file
## [0.3.0] - 2026-07-22

### Features

- Add reconstructed particle

### Bug fixes

- Pin host root_base to a C++23 ROOT build
## [0.2.0] - 2026-07-16

### Features

- *(doxygen)* Add API documentation via Doxygen and GitHub Pages
- *(lint)* Enforce conventional commits with commitizen
- Enable consumption as a pixi source dependency
- Add canonical unit vocabulary via mp-units

### Refactor

- Drop redundant CMAKE_CXX_STANDARD from pixi build args

### Documentation

- Link Doxygen API reference from README
- Add CONTRIBUTING with prek hook setup
- Align SPDX guidance with aggregate REUSE metadata

### Styling

- Reformat CMakeLists.txt with gersemi 0.27.7

### Testing

- Add TTree and RNTuple round-trip tests
- Add SimParticle and RecParticle view round-trips

### Miscellaneous

- Lint with prek via pixi
- Enable Renovate via shared preset
- Build and test via shared pixi workflow
- Add concurrency control and scheduled lock updates
## [0.1.0] - 2026-06-19

### Features

- Add project infrastructure
- Add SHiP event data model with ROOT dictionary
- Add `RecParticle`

### Documentation

- Add data model hierarchy diagrams
- List RecParticle in README data classes table

### Styling

- Apply clang-format, gersemi and pre-commit fixes
- Reorder RecParticle.hpp includes to satisfy cpplint

### Miscellaneous

- Record formatting commit in git-blame-ignore-revs
- Add git-cliff configuration for changelog generation
- Add release automation via git-cliff
