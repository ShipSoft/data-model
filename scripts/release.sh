#!/usr/bin/env bash
# SPDX-License-Identifier: LGPL-3.0-or-later
# Copyright (C) CERN for the benefit of the SHiP Collaboration
#
# Cut a release: bump CMakeLists.txt VERSION, regenerate CHANGELOG.md via
# git-cliff and create a release commit. Does NOT tag or push: merges into
# main rewrite the commit, so the tag goes on main after the release PR lands.

set -euo pipefail

usage() {
    cat <<'EOF'
Usage: scripts/release.sh <version>

  <version>   semver without leading 'v', e.g. 0.2.0

The script must be run from a clean working tree. It will:
  1. bump the VERSION line in CMakeLists.txt
  2. bump version and date-released in CITATION.cff (if present)
  3. bump the [package] version in pixi.toml (if present)
  4. write the frozen compatibility files tests/data/reference_v<version>.root,
     reco_fixture_v<version>.root and calo_fixture_v<version>.root, refresh
     the schema snapshot and run the test suite (requires pixi)
  5. regenerate CHANGELOG.md with `git cliff --tag v<version>`
  6. create commit `chore(release): v<version>`

No tag is created and nothing is pushed. Open a pull request for the release
commit and, once it is merged, find the release commit on main and tag it.
Use its SHA rather than origin/main, which may have moved on since the merge:
  git fetch origin
  git log --oneline -E --grep='^chore\(release\): v<version>( |$)' origin/main
  git tag -a v<version> <sha> -m "Release v<version>"
  git push origin v<version>
The Release workflow then publishes the GitHub release.
EOF
}

if [[ $# -ne 1 ]]; then
    usage >&2
    exit 64
fi

case "$1" in
    -h|--help) usage; exit 0 ;;
esac

VERSION="$1"
TAG="v${VERSION}"

if ! [[ "${VERSION}" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "error: version must match MAJOR.MINOR.PATCH (got: ${VERSION})" >&2
    exit 64
fi

REPO_ROOT="$(git rev-parse --show-toplevel)"
cd "${REPO_ROOT}"

if ! git cliff --version >/dev/null 2>&1; then
    echo "error: 'git cliff' not available; install git-cliff (https://git-cliff.org/)" >&2
    exit 69
fi

if ! git diff --quiet || ! git diff --cached --quiet; then
    echo "error: working tree is dirty; commit or stash changes first" >&2
    exit 65
fi

BRANCH="$(git rev-parse --abbrev-ref HEAD)"
if [[ "${BRANCH}" != "main" ]]; then
    echo "warning: on branch '${BRANCH}', not 'main'" >&2
fi

if git rev-parse --verify --quiet "refs/tags/${TAG}" >/dev/null; then
    echo "error: tag ${TAG} already exists" >&2
    exit 65
fi

# Everything below mutates the working tree. Any failure -- a read-only file, a
# failing build or test run, a `git cliff` error, an interrupted commit -- must
# leave the repository as we found it, so record each file as it is first
# touched and restore the lot on a non-zero exit. `git checkout HEAD --`
# (rather than `git checkout --`) also resets the index, covering failures
# after the files have been staged. RELEASE_DISCARD holds untracked artefacts
# that are removed rather than restored (the provisional compatibility files).
RELEASE_FILES=()
RELEASE_DISCARD=()
restore_release_files() {
    local status=$?
    if [[ ${status} -eq 0 ]]; then
        return 0
    fi
    # The provisional files may already be staged for the release commit (when
    # the commit itself fails); unstage them too, or the next attempt would
    # stop at the clean-index check.
    git rm --cached -q --ignore-unmatch -- ${RELEASE_DISCARD[@]+"${RELEASE_DISCARD[@]}"} 2>/dev/null || true
    rm -f ${RELEASE_DISCARD[@]+"${RELEASE_DISCARD[@]}"}
    local file
    for file in ${RELEASE_FILES[@]+"${RELEASE_FILES[@]}"}; do
        # Best effort, one file at a time: a path git cannot restore (an
        # as-yet-untracked CHANGELOG.md, say) must not block the others.
        git checkout HEAD -- "${file}" 2>/dev/null || true
    done
    return 0
}
trap restore_release_files EXIT

CMAKE_FILE="CMakeLists.txt"
# Match the project's three-component VERSION token. Tolerates both styles:
#   project(Foo VERSION 0.1.0 LANGUAGES CXX)               # inline
#   project(Foo                                            # multi-line
#       VERSION 0.1.0 ...
#   )
# `cmake_minimum_required(VERSION 3.24)` is not matched because its version is
# only two-component.
VERSION_RE='(^|[[:space:](])VERSION[[:space:]]+[0-9]+\.[0-9]+\.[0-9]+'
if ! grep -qE "${VERSION_RE}" "${CMAKE_FILE}"; then
    echo "error: could not find VERSION line in ${CMAKE_FILE}" >&2
    exit 70
fi

RELEASE_FILES+=("${CMAKE_FILE}")
sed -i -E "s/((^|[[:space:](])VERSION[[:space:]]+)[0-9]+\.[0-9]+\.[0-9]+/\1${VERSION}/" "${CMAKE_FILE}"

if ! grep -qE "(^|[[:space:](])VERSION[[:space:]]+${VERSION//./\\.}([[:space:])]|$)" "${CMAKE_FILE}"; then
    echo "error: failed to update VERSION in ${CMAKE_FILE}" >&2
    exit 70
fi

# A present-but-unbumpable CITATION.cff is an error, not a silent no-op: the
# release commit would otherwise stage a stale citation version.
CITATION_FILE="CITATION.cff"
if [[ -f "${CITATION_FILE}" ]]; then
    if ! grep -qE '^version: ' "${CITATION_FILE}"; then
        echo "error: could not find version line in ${CITATION_FILE}" >&2
        exit 70
    fi
    RELEASE_FILES+=("${CITATION_FILE}")
    sed -i -E "s/^version: .*/version: ${VERSION}/" "${CITATION_FILE}"
    sed -i -E "s/^date-released: .*/date-released: \"$(date -u +%Y-%m-%d)\"/" "${CITATION_FILE}"
    if ! grep -qE "^version: ${VERSION//./\\.}$" "${CITATION_FILE}"; then
        echo "error: failed to update version in ${CITATION_FILE}" >&2
        exit 70
    fi
fi

# Bump the [package] version in pixi.toml so the source dependency and the
# conda recipe stay in lockstep with the tag. A pixi.toml without a [package]
# section has no version to bump, so the top-level key being absent is a clean
# no-op; but exactly one must match when it is present, because anything else
# means the anchor no longer picks out the key we think it does -- and a silent
# skip here would tag a release carrying a stale package version. Anchored at
# column 0, it never matches the inline `version =` fields of
# [package.build]/host-dependency tables.
PIXI_FILE="pixi.toml"
if [[ -f "${PIXI_FILE}" ]]; then
    PIXI_MATCHES="$(grep -cE '^version = "[0-9]+\.[0-9]+\.[0-9]+"$' "${PIXI_FILE}" || true)"
    if [[ "${PIXI_MATCHES}" -gt 1 ]]; then
        echo "error: expected at most one top-level version key in ${PIXI_FILE} (found ${PIXI_MATCHES})" >&2
        exit 70
    fi
    if [[ "${PIXI_MATCHES}" -eq 1 ]]; then
        RELEASE_FILES+=("${PIXI_FILE}")
        sed -i -E "s/^version = \"[0-9]+\.[0-9]+\.[0-9]+\"$/version = \"${VERSION}\"/" "${PIXI_FILE}"
        if ! grep -qE "^version = \"${VERSION//./\\.}\"$" "${PIXI_FILE}"; then
            echo "error: failed to update version in ${PIXI_FILE}" >&2
            exit 70
        fi
    elif grep -qE '^\[package\]' "${PIXI_FILE}"; then
        echo "error: ${PIXI_FILE} has a [package] section but no bumpable top-level version key" >&2
        exit 70
    fi
fi

# Freeze the compatibility files for this release: the reference file and the
# reconstruction and CaloHit fixtures, written from exactly the code being
# tagged, with the ROOT version pinned in pixi.lock at this moment — capturing
# both the schema and the writing ROOT (see tests/data/README.md). The
# snapshot regen should be a no-op if CI was green; the test run gates the
# release on the compat suite, including the new files (picked up via the
# CMake globs).
if ! command -v pixi >/dev/null 2>&1; then
    echo "error: 'pixi' not available; needed to write the compatibility reference file" >&2
    exit 69
fi
# writer and frozen file, one pair per compatibility file.
FROZEN_WRITERS=(write_reference write_reco_fixture write_calo_fixture)
FROZEN_FILES=(
    "tests/data/reference_${TAG}.root"
    "tests/data/reco_fixture_${TAG}.root"
    "tests/data/calo_fixture_${TAG}.root"
)
for frozen in "${FROZEN_FILES[@]}"; do
    if [[ -e "${frozen}" ]]; then
        echo "error: ${frozen} already exists; frozen compatibility files are never rewritten" >&2
        echo "hint: a file left over from an interrupted release attempt is safe to remove" >&2
        exit 65
    fi
done
pixi run build
# The compat suite is only built when build/ was configured with testing on;
# fail here rather than on a bare "No such file" further down.
for writer in "${FROZEN_WRITERS[@]}"; do
    if [[ ! -x "./build/tests/${writer}" ]]; then
        echo "error: ./build/tests/${writer} missing; reconfigure build/ with BUILD_TESTING=ON" >&2
        exit 70
    fi
done
for i in "${!FROZEN_FILES[@]}"; do
    frozen="${FROZEN_FILES[${i}]}"
    # Write atomically: never leave a partial file at the frozen path (the
    # exists-check above would otherwise block a retry after a failed write).
    tmp="${frozen}.tmp"
    # The file stays provisional until the release commit exists: on any
    # failure remove it, together with any partial temporary, so no file that
    # is not part of a release is left behind and the exists-check above does
    # not block a retry. It has to sit at its frozen path while the tests run,
    # because the compat suite discovers the files through the CMake globs.
    # Hand the paths to the restore trap rather than installing a second EXIT
    # trap, which would displace it and leak the version bumps on a failing
    # test run.
    RELEASE_DISCARD+=("${tmp}" "${frozen}")
    pixi run "./build/tests/${FROZEN_WRITERS[${i}]}" "${tmp}"
    mv "${tmp}" "${frozen}"
done
# Regenerating the snapshot rewrites a tracked file, so it needs restoring too.
RELEASE_FILES+=("tests/data/schema_snapshot.txt")
pixi run update-schema-snapshot
pixi run test

RELEASE_FILES+=("CHANGELOG.md")
git cliff --tag "${TAG}" -o CHANGELOG.md

git add "${RELEASE_FILES[@]}" "${FROZEN_FILES[@]}"
git commit -m "chore(release): ${TAG}"

cat <<EOF

Release commit for ${TAG} created on branch '${BRANCH}'. No tag was created.

Next steps:
  1. git push origin ${BRANCH}, open a pull request and merge it
  2. once it is on main, find the merged release commit and tag that SHA
     (not origin/main, which may have moved on since the merge):
       git fetch origin
       git log --oneline -E --grep='^chore\(release\): ${TAG//./\\.}( |\$)' origin/main
       git tag -a ${TAG} <sha> -m "Release ${TAG}"
       git push origin ${TAG}
     The Release workflow then publishes the GitHub release.
EOF
