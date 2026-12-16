#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# fetch-manual.sh — download the pinned VanguardMod manual PDFs (English
# and German) from a
# published release of vanguardmod/vanguard-manual, so the packaging job can put it
# into the server release ZIP under manual/ (the client ZIP gets none) and
# release.yml can attach it as a separate asset.
#
# Only the PDFs (owner decision): one file per language that opens
# everywhere and prints well. Both languages (since the release after
# v0.9.0, owner decision 2026-12-05: everything bilingual EN+DE): the
# docs release has vanguardmod-manual-<mv>.pdf (English) and
# vanguardmod-manual-<mv>-de.pdf (German), and both are required — a
# manual bundle with only one language counts as missing (all or
# nothing, same failure policy as below). The docs release also has a single-file HTML and a -web.zip;
# those are for hosting the manual online and are not bundled.
#
# Usage:
#   TAG=<mod tag or empty> scripts/ci/fetch-manual.sh <out-dir>
#
#   <out-dir>   created if missing; receives exactly
#               vanguardmod-manual-<mv>.pdf and
#               vanguardmod-manual-<mv>-de.pdf (original asset names,
#               <mv> = the pinned manual tag) or nothing at all.
#
# Environment:
#   TAG                  the mod release tag being built (vX.Y.Z,
#                        vX.Y.Z-rcN) or empty for PR/main CI runs.
#   GH_TOKEN             token for `gh` (CI: github.token; the docs repo
#                        is public, so read access to public repos is
#                        all it needs).
#   VG_MANUAL_VERSION_FILE  default docs/MANUAL_VERSION
#   VG_MANUAL_REPO       default vanguardmod/vanguard-manual
#   GITHUB_OUTPUT        if set, `manual=<mv>` (or `manual=` when no
#                        manual was fetched) is appended there; it is
#                        always printed on stdout too.
#
# WHY pinned (docs/MANUAL_VERSION) and not "latest": reproducible builds.
# Re-running the same tag packs the same manual, and a manual written for
# a newer mod can never slip into an older mod's download.
#
# Failure policy (decided for the bundled-manual change):
#   * final tag (vX.Y.Z, no "-"):  anything wrong — manual release not
#     published, asset missing, empty file, PDF without %PDF magic —
#     FAILS the job. A final release is what players download; shipping
#     it without (or with a broken) manual must be a deliberate bump of
#     docs/MANUAL_VERSION, not an accident.
#   * rc tag (contains "-") and PR/main CI (empty TAG): the same problems
#     only WARN and the ZIPs are built without manual/. Release
#     candidates are cut while the matching manual is still being
#     written, and a docs-repo hiccup must not block every PR.
#   * a malformed docs/MANUAL_VERSION always fails: that is a bug in
#     this repo and should be caught by the PR that introduces it.
#   * tag builds also check that the manual's Appendix B was built for
#     this tag from the same mod sources (the docs release's
#     vanguardmod-manual-<mv>-reference.json, see "Appendix B must
#     describe THIS mod release" below): final tag -> fail, rc -> warn
#     but keep the manual, no tag -> not checked.
#
# Local copy (v0.25.1): the job's token only reads its own repository.
# While the manual repository is private the release is not visible to it.
# A self-hosted runner may therefore keep the release's files in
#   ${VG_MANUAL_DIR:-$HOME/vanguardmod-manual}/<mv>/
# It is used only when GitHub does not show the release, and every check
# above (both PDFs, %PDF magic, Appendix B for this tag and commit) runs on
# it unchanged.
#
# Extra environment: VG_MOD_SRC (default .) = the mod checkout the
# tagged tree is compared in (tests/fetchmanual/run_tests.sh).
#
# Exit status: 0 = manual fetched, or skipped with a warning (see
# policy); 1 = failure; 2 = usage error.

set -euo pipefail

if [ $# -ne 1 ]; then
	echo "usage: TAG=<tag> $0 <out-dir>" >&2
	exit 2
fi
OUT="$1"
TAG="${TAG:-}"
VERSION_FILE="${VG_MANUAL_VERSION_FILE:-docs/MANUAL_VERSION}"
REPO="${VG_MANUAL_REPO:-vanguardmod/vanguard-manual}"

# emit <value> — publish the result for later workflow steps.
emit() {
	echo "manual=$1"
	if [ -n "${GITHUB_OUTPUT:-}" ]; then
		echo "manual=$1" >>"${GITHUB_OUTPUT}"
	fi
}

# First line that is neither blank nor a comment = the pinned tag.
if [ ! -f "${VERSION_FILE}" ]; then
	echo "::error::${VERSION_FILE} not found (it pins the manual release bundled into the ZIPs)"
	exit 1
fi
# (`|| true`: an all-comment file must reach the format check below
# instead of silently killing the script via set -e/pipefail.)
MV="$(grep -Ev '^[[:space:]]*(#|$)' "${VERSION_FILE}" | head -n1 | tr -d '[:space:]' || true)"
if ! [[ "${MV}" =~ ^v[0-9]+\.[0-9]+\.[0-9]+(-[0-9A-Za-z.]+)?$ ]]; then
	echo "::error::${VERSION_FILE}: '${MV}' is not a manual tag like v0.5.0"
	exit 1
fi

# Decide how strict to be (see "Failure policy" above).
if [ -n "${TAG}" ] && [[ "${TAG}" != *-* ]]; then
	STRICT=1
	WHAT="final release ${TAG}"
else
	STRICT=0
	WHAT="${TAG:-CI run (no tag)}"
fi

# problem <message> — fail (final tag) or warn and ship without manual.
problem() {
	rm -rf "${OUT}"
	if [ "${STRICT}" -eq 1 ]; then
		echo "::error::manual ${MV} for ${WHAT}: $1 — publish manual ${MV} (${REPO}) first or bump docs/MANUAL_VERSION"
		exit 1
	fi
	echo "::warning::manual ${MV}: $1 — ${WHAT} is packaged WITHOUT manual/ (allowed for pre-releases and CI only)"
	emit ""
	exit 0
}

# English + German PDF (see header). Both are checked the same way.
PDFS=("vanguardmod-manual-${MV}.pdf" "vanguardmod-manual-${MV}-de.pdf")

LOCAL="${VG_MANUAL_DIR:-${HOME:-/nonexistent}/vanguardmod-manual}/${MV}"
if gh release view "${MV}" -R "${REPO}" --json tagName >/dev/null 2>&1; then
	LOCAL=""
elif [ -d "${LOCAL}" ]; then
	echo "::notice::manual ${MV}: ${REPO} is not readable with this token, using the runner's local copy"
else
	problem "release ${MV} not found in ${REPO} (not published yet?)"
fi

# get_asset <name> <dir>: one release asset, from GitHub or the local copy.
get_asset() {
	if [ -n "${LOCAL}" ]; then
		cp -- "${LOCAL}/$1" "$2/"
	else
		gh release download "${MV}" -R "${REPO}" -D "$2" -p "$1" --clobber
	fi
}

rm -rf "${OUT}"
mkdir -p "${OUT}"
for PDF in "${PDFS[@]}"; do
	if ! get_asset "${PDF}" "${OUT}"; then
		problem "download of ${PDF} failed"
	fi
	[ -s "${OUT}/${PDF}" ] || problem "${PDF} missing or empty in release ${MV}"
	[ "$(head -c 4 "${OUT}/${PDF}")" = "%PDF" ] || problem "${PDF} does not start with %PDF"
done

# --- Appendix B must describe THIS mod release ---------------------------
# WHY: the PDFs above are the canonical docs release PDFs (the docs
# web-bundle workflow no longer replaces them; changed together with this
# check). Their Appendix B (generated cvar/command reference) is built
# once, at docs release time, from the mod source pinned in the docs
# repo's MOD_SOURCE ("<mod tag> <commit sha>", before this tag exists).
# Before, a manual built from the PREVIOUS mod release was bundled without
# notice and its PDFs were rebuilt on the docs release afterwards, so the
# ZIP and the docs release carried different PDFs. The docs release
# attaches vanguardmod-manual-<mv>-reference.json (mod_ref + commit the
# PDFs were built from); this tag must be that mod_ref, and the tagged
# tree must not differ from that commit in any file the generator reads
# (the release-prep commit after the pin touches only notes/version
# files, so it may sit on top).
#
# Only for tag builds (PR/main CI has no tag to compare with). Final
# tags fail on any mismatch, like a missing manual; rc tags only warn and
# keep the manual, because an rc is cut while the manual is still moving.
# A docs release older than this check has no -reference.json: that is a
# mismatch too (a final tag needs a manual released with the pin).
mismatch() {
	if [ "${STRICT}" -eq 1 ]; then
		rm -rf "${OUT}"
		echo "::error::manual ${MV} for ${WHAT}: $1 — release a manual with MOD_SOURCE '${TAG} <commit>' (${REPO}) and bump docs/MANUAL_VERSION"
		exit 1
	fi
	echo "::warning::manual ${MV} for ${WHAT}: $1 (bundled anyway: allowed for pre-releases only)"
}
# The paths tools/gen_reference.py (docs repo) reads: SOURCE_ROOTS
# (src) and its build files (RE_BUILD_FILE). Keep in step.
REF_PATHS=(src CMakeLists.txt cmake .github/workflows)
# Mod checkout to compare in (the packaging job runs from its root;
# tests/fetchmanual points it at a scratch repository).
MOD_SRC="${VG_MOD_SRC:-.}"
if [ -n "${TAG}" ]; then
	REF_JSON="vanguardmod-manual-${MV}-reference.json"
	REF_DIR="$(mktemp -d)"
	if ! get_asset "${REF_JSON}" "${REF_DIR}"; then
		mismatch "${REF_JSON} missing (docs release made before the Appendix B pin)"
	else
		# -I: the JSON is a downloaded file; parse it with no local
		# modules on the path. Prints "<mod_ref> <commit>" ("-" if absent).
		read -r REF_TAG REF_SHA < <(python3 -I -c 'import json,sys; d = json.load(open(sys.argv[1])); print(d.get("mod_ref") or "-", d.get("commit") or "-")' "${REF_DIR}/${REF_JSON}" 2>/dev/null || echo "- -")
		# The commit being released: the tag if it exists here (release
		# builds check out with full history and tags), else HEAD.
		TARGET="$(git -C "${MOD_SRC}" rev-parse -q --verify "refs/tags/${TAG}^{commit}" || git -C "${MOD_SRC}" rev-parse HEAD)"
		# An rc (v0.24.0-rc1) of the pinned release (v0.24.0) counts as
		# the same mod release: the pin names the final tag.
		if [ "${REF_TAG}" != "${TAG}" ] && [ "${REF_TAG}" != "${TAG%%-*}" ]; then
			mismatch "Appendix B was built for mod '${REF_TAG}', not ${TAG}"
		elif ! [[ "${REF_SHA}" =~ ^[0-9a-f]{40}$ ]]; then
			mismatch "${REF_JSON} has no valid commit ('${REF_SHA}')"
		elif ! git -C "${MOD_SRC}" cat-file -e "${REF_SHA}^{commit}" 2>/dev/null \
			&& ! git -C "${MOD_SRC}" fetch -q --depth=1 origin "${REF_SHA}" 2>/dev/null; then
			mismatch "commit ${REF_SHA} (Appendix B source) not found in this repository"
		elif ! git -C "${MOD_SRC}" diff --quiet "${REF_SHA}" "${TARGET}" -- "${REF_PATHS[@]}"; then
			mismatch "Appendix B was built from ${REF_SHA:0:7}, but ${TAG} (${TARGET:0:7}) differs in $(git -C "${MOD_SRC}" diff --name-only "${REF_SHA}" "${TARGET}" -- "${REF_PATHS[@]}" | wc -l) generator input file(s)"
		else
			echo "manual ${MV}: Appendix B built for ${REF_TAG} from ${REF_SHA:0:7}, same generator inputs as ${TAG} (${TARGET:0:7})"
		fi
	fi
	rm -rf "${REF_DIR:?}"
fi

ls -l "${OUT}"
emit "${MV}"
