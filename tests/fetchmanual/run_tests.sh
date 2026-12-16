#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
#
# tests/fetchmanual/run_tests.sh - scripts/ci/fetch-manual.sh, offline.
#
# A fake `gh` (first on PATH) serves a made-up docs release from a
# scratch directory, and a scratch git repository plays the mod checkout
# (VG_MOD_SRC). Checks:
#   1. no tag (PR/main CI): PDFs fetched, Appendix B not checked;
#   2. final tag, manual built for this tag from the tagged commit: ok;
#   3. final tag, built from an older commit whose generator inputs
#      (src/ ...) are the same, only docs/ changed since: ok (the
#      release-prep commit on top of the pinned commit);
#   4. final tag, src/ changed since the pinned commit: fails;
#   5. final tag, manual built for another mod tag: fails;
#   6. final tag, docs release without -reference.json: fails;
#   7. rc tag with a mismatch: warns, keeps the manual, exit 0;
#   8. missing manual release on an rc tag: warns, no manual (old policy);
#   9. release not visible, the runner's local copy fits: used;
#  10. the local copy is checked like a download (wrong mod tag: fails).
#
# WHY: the check guards the rule that the PDFs in the mod ZIP are the
# canonical docs release PDFs with an Appendix B for exactly this mod
# release (see the comment in fetch-manual.sh). Needs bash, git,
# python3; no network, about a second.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "${T:?}"' EXIT

PASS=0
FAIL=0
ok()  { PASS=$((PASS + 1)); echo "  [ok]   $*"; }
bad() { FAIL=$((FAIL + 1)); echo "  [FAIL] $*"; }

# --- fake gh: "release view <tag>" and "release download <tag> -D dir -p name"
# served from ${FAKE_RELEASES}/<tag>/<asset>.
mkdir -p "${T}/bin"
cat >"${T}/bin/gh" <<'GH'
#!/usr/bin/env bash
set -euo pipefail
[ "$1" = release ] || exit 1
cmd="$2" tag="$3"; shift 3
dir="${FAKE_RELEASES}/${tag}"
[ -d "${dir}" ] || exit 1
[ "${cmd}" = view ] && exit 0
out="" pat=""
while [ $# -gt 0 ]; do
	case "$1" in
		-D) out="$2"; shift 2 ;;
		-p) pat="$2"; shift 2 ;;
		*) shift ;;
	esac
done
[ -f "${dir}/${pat}" ] || exit 1
cp "${dir}/${pat}" "${out}/"
GH
chmod +x "${T}/bin/gh"
export PATH="${T}/bin:${PATH}" FAKE_RELEASES="${T}/releases"

# The runner's local copy of the manual (9./10.); must not be the real one.
LOCALDIR="${T}/no-local-copy"

# --- scratch mod repository: pinned commit A, release-prep B (docs only),
# src change C.
M="${T}/mod"
git init -q "${M}"
git -C "${M}" config user.email ci@example.invalid
git -C "${M}" config user.name ci
mkdir -p "${M}/src" "${M}/docs"
printf 'v0.99.0\n' >"${M}/docs/MANUAL_VERSION"
echo 'int a;' >"${M}/src/a.c"
git -C "${M}" add -A && git -C "${M}" commit -qm A
A="$(git -C "${M}" rev-parse HEAD)"
echo 'notes' >"${M}/docs/RELEASE_NOTES.md"
git -C "${M}" add -A && git -C "${M}" commit -qm B
B="$(git -C "${M}" rev-parse HEAD)"
echo 'int b;' >>"${M}/src/a.c"
git -C "${M}" add -A && git -C "${M}" commit -qm C
C="$(git -C "${M}" rev-parse HEAD)"

# release <mod_ref> <commit|""> : (re)create docs release v0.99.0; an
# empty mod_ref leaves out -reference.json (docs release before the pin).
release() {
	rm -rf "${FAKE_RELEASES:?}"
	local d="${FAKE_RELEASES}/v0.99.0"
	mkdir -p "${d}"
	printf '%%PDF-1.4 en\n' >"${d}/vanguardmod-manual-v0.99.0.pdf"
	printf '%%PDF-1.4 de\n' >"${d}/vanguardmod-manual-v0.99.0-de.pdf"
	if [ -n "$1" ]; then
		printf '{"mod_ref": "%s", "commit": "%s", "cvars": []}\n' "$1" "$2" \
			>"${d}/vanguardmod-manual-v0.99.0-reference.json"
	fi
}

# run <name> <want exit> <want manual (1/0)> <tag> <checkout commit>
run() {
	local name="$1" want_rc="$2" want_pdf="$3" tag="$4" at="$5" rc=0
	git -C "${M}" checkout -q "${at}"
	git -C "${M}" tag -d "${tag}" >/dev/null 2>&1 || true
	[ -z "${tag}" ] || git -C "${M}" tag "${tag}" "${at}"
	rm -rf "${T:?}/out"
	(cd "${M}" && TAG="${tag}" VG_MOD_SRC="${M}" VG_MANUAL_VERSION_FILE="${M}/docs/MANUAL_VERSION" VG_MANUAL_DIR="${LOCALDIR}" \
		"${ROOT}/scripts/ci/fetch-manual.sh" "${T}/out") >"${T}/log" 2>&1 || rc=$?
	local have_pdf=0
	[ -s "${T}/out/vanguardmod-manual-v0.99.0.pdf" ] && have_pdf=1
	if [ "${rc}" = "${want_rc}" ] && [ "${have_pdf}" = "${want_pdf}" ]; then
		ok "${name}"
	else
		bad "${name}: exit ${rc} (want ${want_rc}), manual ${have_pdf} (want ${want_pdf})"
		sed 's/^/         /' "${T}/log"
	fi
}

# has <name> <regex> : the last run's output names the expected reason
# (a failure for some other reason would pass the exit-code check).
has() {
	if grep -q -- "$2" "${T}/log"; then ok "$1 message: $2"; else bad "$1 message '$2' missing:"; sed 's/^/         /' "${T}/log"; fi
}

echo "== fetch-manual.sh Appendix B check"
release v0.99.0 "${A}"
run "1. no tag: not checked"                       0 1 ""            "${C}"
run "2. final tag on the pinned commit"            0 1 v0.99.0       "${A}"
run "3. final tag on release-prep (docs only)"     0 1 v0.99.0       "${B}"
run "4. final tag, src changed since the pin"      1 0 v0.99.0       "${C}"
has "4b" '::error::.*differs in 1 generator input'
release v0.98.0 "${A}"
run "5. final tag, manual built for another tag"   1 0 v0.99.0       "${A}"
has "5b" "::error::.*built for mod 'v0.98.0', not v0.99.0"
release "" ""
run "6. final tag, no -reference.json"             1 0 v0.99.0       "${A}"
has "6b" '::error::.*-reference.json missing'
release v0.99.0 "${A}"
run "7. rc tag, mismatch only warns"               0 1 v0.99.0-rc1   "${C}"
has "7b" '::warning::.*differs in 1 generator input'
rm -rf "${FAKE_RELEASES:?}"
run "8. rc tag, manual release missing"            0 0 v0.99.0-rc1   "${A}"
# 9./10.: private manual repository, files kept on the self-hosted runner.
# Moving the fake release away makes it invisible to the fake gh.
mkdir -p "${T}/local9" "${T}/local10"
release v0.99.0 "${A}"
mv "${FAKE_RELEASES}/v0.99.0" "${T}/local9/"
LOCALDIR="${T}/local9"
run "9. final tag, local copy"                     0 1 v0.99.0       "${A}"
has "9b" "using the runner's local copy"
release v0.98.0 "${A}"
mv "${FAKE_RELEASES}/v0.99.0" "${T}/local10/"
LOCALDIR="${T}/local10"
run "10. local copy for another mod tag"           1 0 v0.99.0       "${A}"
has "10b" "::error::.*built for mod 'v0.98.0', not v0.99.0"

echo "== ${PASS} passed, ${FAIL} failed"
[ "${FAIL}" -eq 0 ]
