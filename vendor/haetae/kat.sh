#!/usr/bin/env bash
## SPDX-License-Identifier: MIT
##
## kat.sh — build HAETAE from source and verify that the generated Known Answer
## Tests (KAT) match the committed reference files under kat/.
##
## This is the single source of truth for KAT testing, used both locally and by
## .github/workflows/kat.yml.  The committed kat/ files are "golden" files: the
## invariant is that a fresh build of src/ reproduces them byte-for-byte.
##
##   ./kat.sh check  [variant ...]   build + generate + diff against kat/  (CI)
##   ./kat.sh update [variant]       regenerate and OVERWRITE kat/         (dev)
##   ./kat.sh list                   show variants and this CPU's ISA support
##
## variants:
##   ref      reference_implementation
##   avx2     optimized_implementation, AVX2 baseline
##   avx512   optimized_implementation, AVX2 + AVX-512  (opt-in)
##   aes      optimized_implementation, AVX2 + AES-CTR streams (HAETAE_USE_AES).
##            Its outputs differ from the other variants and are not committed:
##            the SHA-256 of each of its .rsp files is pinned in
##            kat/SHA256SUMS.aes instead.
##   simd128  optimized_implementation, portable 128-bit SIMD C
##            (HAETAE_USE_SIMD128; any CPU)
##   all      ref avx2 avx512 aes simd128  (variants the CPU can't run are skipped)
##
## The variants other than ref need optimized_implementation/. In a tree without
## it, such as the published archive of the reference implementation, `check`
## and `check all` skip them, so `./kat.sh check` checks ref only, and naming
## one of them is an error.
##
## `update` defaults to `ref`: the reference implementation defines the KAT and
## the optimized variants must match it.  `update aes` re-pins
## kat/SHA256SUMS.aes.  See kat/README.md, where present, for the workflow to
## follow when a change legitimately alters the KAT.

set -euo pipefail

# ----------------------------- repo config ---------------------------------
SCHEME="haetae"
KAT_PREFIX="PQCsignKAT_haetae"
MODES=(mode2 mode3 mode5)
CMAKE_DISABLE_TESTS="-DHAETAE_BUILD_TEST=OFF"
CMAKE_ENABLE_AVX512="-DHAETAE_USE_AVX512=ON"
CMAKE_ENABLE_AES="-DHAETAE_USE_AES=ON"
CMAKE_ENABLE_SIMD128="-DHAETAE_USE_SIMD128=ON"
# ---------------------------------------------------------------------------

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
KAT_DIR="${REPO_ROOT}/kat"
SUMS_FILE="${KAT_DIR}/SHA256SUMS"
AES_SUMS_FILE="${KAT_DIR}/SHA256SUMS.aes"
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)"
DIFF_CONTEXT_LINES="${KAT_DIFF_LINES:-15}"

C_RED=$'\033[31m'; C_GRN=$'\033[32m'; C_YEL=$'\033[33m'; C_RST=$'\033[0m'
[ -t 1 ] || { C_RED=""; C_GRN=""; C_YEL=""; C_RST=""; }

die()  { echo "${C_RED}error:${C_RST} $*" >&2; exit 1; }
warn() { echo "${C_YEL}warning:${C_RST} $*" >&2; }

sha256_of() {
  if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1
  else shasum -a 256 "$1" | cut -d' ' -f1; fi
}

impl_dir_for() {
  case "$1" in
    ref) echo "reference_implementation" ;;
    avx2|avx512|aes|simd128) echo "optimized_implementation" ;;
    *) die "unknown variant: $1 (expected ref|avx2|avx512|aes|simd128)" ;;
  esac
}
# true when the implementation directory of the variant is in this tree
impl_present() { [ -d "${REPO_ROOT}/$(impl_dir_for "$1")" ]; }

build_dir_for() { echo "${REPO_ROOT}/$(impl_dir_for "$1")/build/kat-$1"; }

cpu_flag() {
  if [ -r /proc/cpuinfo ]; then grep -qw "$1" /proc/cpuinfo
  elif command -v sysctl >/dev/null 2>&1; then
    sysctl -a 2>/dev/null | tr 'A-Z.' 'a-z ' | grep -qw "$1"
  else return 1; fi
}
cpu_supports() {
  case "$1" in
    ref|simd128) return 0 ;;
    avx2) cpu_flag avx2 ;;
    avx512) cpu_flag avx512f && cpu_flag avx512bw && cpu_flag avx512dq && cpu_flag avx512vl ;;
    aes) cpu_flag avx2 && cpu_flag aes ;;
  esac
}

# Configure + build only the KAT targets for a variant.
build_variant() {
  local variant="$1"
  local src="${REPO_ROOT}/$(impl_dir_for "$variant")"
  local build; build="$(build_dir_for "$variant")"
  # set every ISA option, so that a cache left by another configuration of
  # the same build dir cannot change what is tested
  local -a extra=()
  case "$variant" in
    avx2)   extra=(-DHAETAE_USE_AVX512=OFF -DHAETAE_USE_AES=OFF -DHAETAE_USE_SIMD128=OFF) ;;
    avx512) extra=("${CMAKE_ENABLE_AVX512}" -DHAETAE_USE_AES=OFF -DHAETAE_USE_SIMD128=OFF) ;;
    aes)    extra=("${CMAKE_ENABLE_AES}" -DHAETAE_USE_AVX512=OFF -DHAETAE_USE_SIMD128=OFF) ;;
    simd128) extra=("${CMAKE_ENABLE_SIMD128}" -DHAETAE_USE_AVX512=OFF -DHAETAE_USE_AES=OFF) ;;
  esac
  local -a targets=(); local m
  for m in "${MODES[@]}"; do targets+=("${SCHEME}-${m}-kat"); done

  echo "==> configuring ${variant} (${src##*/})"
  cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release "${CMAKE_DISABLE_TESTS}" ${extra[@]+"${extra[@]}"}
  echo "==> building ${variant}: ${targets[*]}"
  cmake --build "$build" --target "${targets[@]}" -j "$JOBS"
}

# Run every mode's KAT binary in a clean output dir; echo that dir.
# Returns non-zero if a KAT binary fails (e.g. a signature does not verify):
# it writes each record before checking it, so its output alone can match.
# (set -e does not apply inside the $(...) the callers run this in.)
generate_kat() {
  local variant="$1"
  local build; build="$(build_dir_for "$variant")"
  local out="${build}/kat-out"; local m
  rm -rf "$out"; mkdir -p "$out"
  for m in "${MODES[@]}"; do
    if ! ( cd "$out" && "${build}/bin/${SCHEME}-${m}-kat" >"${build}/kat-${m}.log" 2>&1 ); then
      echo "${C_RED}error:${C_RST} ${SCHEME}-${m}-kat (${variant}) failed; last lines of its output:" >&2
      tail -n 20 "${build}/kat-${m}.log" | sed 's/^/    /' >&2
      return 1
    fi
  done
  echo "$out"
}

# The aes variant has no committed .rsp files: the SHA-256 of each is pinned in
# kat/SHA256SUMS.aes. Print the pinned SHA-256 of a file name (empty if none).
pinned_sha256() {
  [ -f "$AES_SUMS_FILE" ] || return 0
  awk -v f="$1" '$2 == f || $2 == "*" f { print $1; exit }' "$AES_SUMS_FILE"
}

# Compare a generated file with its pinned SHA-256; returns non-zero if it
# differs or is not pinned.
check_pinned() {
  local gen="$1" label="$2" want got
  want="$(pinned_sha256 "${gen##*/}")"
  if [ -z "$want" ]; then
    echo "  ${C_RED}[MISS]${C_RST} ${label}: no entry in kat/${AES_SUMS_FILE##*/}"
    return 1
  fi
  got="$(sha256_of "$gen")"
  if [ "$got" = "$want" ]; then
    echo "  ${C_GRN}[PASS]${C_RST} ${label} (SHA-256 pinned in kat/${AES_SUMS_FILE##*/})"
  else
    echo "  ${C_RED}[FAIL]${C_RST} ${label}"
    echo "         pinned sha256   : ${want}"
    echo "         generated sha256: ${got}"
    return 1
  fi
}

cmd_check() {
  local -a variants=("$@")
  # variants named on the command line must be present; the default list and
  # `all` skip the ones whose implementation is not in this tree
  local explicit=1
  if [ ${#variants[@]} -eq 0 ] || [ "${variants[*]}" = "all" ]; then
    variants=(ref avx2 avx512 aes simd128); explicit=0
  fi
  local overall=0 ran=0 variant m ext gen ref

  for variant in "${variants[@]}"; do
    if [ "$variant" = "all" ]; then die "'all' cannot be combined with other variants"; fi
    if ! impl_present "$variant"; then
      if [ "$explicit" -eq 1 ]; then
        die "variant '${variant}' needs $(impl_dir_for "$variant")/, which this tree does not contain"
      fi
      echo "note: $(impl_dir_for "$variant")/ is not in this tree — skipping '${variant}'."
      continue
    fi
    if ! cpu_supports "$variant"; then
      if [ "${KAT_REQUIRE_ALL:-0}" = "1" ]; then
        die "CPU cannot run '${variant}' (missing ISA) and KAT_REQUIRE_ALL=1"
      fi
      warn "CPU cannot run '${variant}' — skipping.  (set KAT_REQUIRE_ALL=1 to make this fatal)"
      continue
    fi
    ran=$((ran+1))
    echo ""; echo "======== KAT check: ${variant} ========"
    build_variant "$variant"
    local out
    if ! out="$(generate_kat "$variant")"; then
      overall=1; echo "  ${C_RED}==> ${variant} FAILED${C_RST} (KAT binary failed)"
      continue
    fi

    local variant_fail=0
    for m in "${MODES[@]}"; do
      for ext in req rsp; do
        gen="${out}/${KAT_PREFIX}_${m}.${ext}"
        if [ "$variant" = "aes" ] && [ "$ext" = "rsp" ]; then
          check_pinned "$gen" "${variant}/${m}.${ext}" || variant_fail=1
          continue
        fi
        ref="${KAT_DIR}/${KAT_PREFIX}_${m}.${ext}"
        if [ ! -f "$ref" ]; then
          echo "  ${C_RED}[MISS]${C_RST} ${variant}/${m}.${ext}: no committed reference"
          variant_fail=1; continue
        fi
        if diff -q "$gen" "$ref" >/dev/null 2>&1; then
          echo "  ${C_GRN}[PASS]${C_RST} ${variant}/${m}.${ext}"
        else
          variant_fail=1
          echo "  ${C_RED}[FAIL]${C_RST} ${variant}/${m}.${ext}"
          echo "         committed sha256: $(sha256_of "$ref")"
          echo "         generated sha256: $(sha256_of "$gen")"
          echo "         differing lines : $(diff "$ref" "$gen" | grep -c '^[<>]' || true)"
          echo "         --- diff (committed <  vs  > generated), first ${DIFF_CONTEXT_LINES} changed lines ---"
          diff "$ref" "$gen" | grep '^[<>]' | head -n "$DIFF_CONTEXT_LINES" | sed 's/^/         /'
        fi
      done
    done
    if [ "$variant_fail" -ne 0 ]; then overall=1; echo "  ${C_RED}==> ${variant} FAILED${C_RST}"
    else echo "  ${C_GRN}==> ${variant} OK${C_RST}"; fi
  done

  # SHA256SUMS integrity check (compact, reviewable guard against partial commits).
  if [ -f "$SUMS_FILE" ]; then
    echo ""; echo "======== SHA256SUMS integrity ========"
    if ( cd "$KAT_DIR" && sha256sum -c --status SHA256SUMS ); then
      echo "  ${C_GRN}[PASS]${C_RST} committed kat/ files match kat/SHA256SUMS"
    else
      overall=1
      echo "  ${C_RED}[FAIL]${C_RST} kat/SHA256SUMS does not match committed kat/ files"
      ( cd "$KAT_DIR" && sha256sum -c SHA256SUMS 2>&1 | grep -v ': OK$' | sed 's/^/         /' ) || true
    fi
  else
    # a missing file must not turn the integrity check into a silent pass
    overall=1
    echo ""; echo "  ${C_RED}[FAIL]${C_RST} kat/SHA256SUMS is missing"
  fi

  echo ""
  if [ "$ran" -eq 0 ]; then
    warn "no variants were runnable on this CPU"
  fi
  if [ "$overall" -ne 0 ]; then
    echo "${C_RED}KAT CHECK FAILED.${C_RST}" >&2
    echo "If this change is an INTENTIONAL KAT update, regenerate and commit:" >&2
    echo "    ./kat.sh update           # regenerates kat/ from reference_implementation" >&2
    echo "    ./kat.sh update aes       # re-pins the AES build in kat/SHA256SUMS.aes" >&2
    echo "    git add kat/ && git commit" >&2
    echo "See kat/README.md, where present, for the full procedure." >&2
    return 1
  fi
  echo "${C_GRN}KAT CHECK PASSED${C_RST} (${ran} variant(s))."
}

cmd_update() {
  local variant="${1:-ref}"
  cpu_supports "$variant" || die "CPU cannot run '${variant}'; pick a variant this machine supports"
  if [ "$variant" = "aes" ]; then cmd_update_aes; return $?; fi
  echo "==> regenerating committed KAT from '${variant}'"
  build_variant "$variant"
  local out
  out="$(generate_kat "$variant")" || die "a KAT binary failed; kat/ was not updated"
  local m ext changed=0
  for m in "${MODES[@]}"; do
    for ext in req rsp; do
      local gen="${out}/${KAT_PREFIX}_${m}.${ext}"
      local ref="${KAT_DIR}/${KAT_PREFIX}_${m}.${ext}"
      if [ -f "$ref" ] && diff -q "$gen" "$ref" >/dev/null 2>&1; then
        echo "  [unchanged] ${m}.${ext}"
      else
        cp -f "$gen" "$ref"
        echo "  ${C_YEL}[updated]${C_RST}   ${m}.${ext}  -> $(sha256_of "$ref")"
        changed=1
      fi
    done
  done
  ( cd "$KAT_DIR" && sha256sum ${KAT_PREFIX}_*.req ${KAT_PREFIX}_*.rsp > SHA256SUMS )
  echo "==> wrote kat/SHA256SUMS"
  if [ "$changed" -eq 0 ]; then
    echo "${C_GRN}KAT already up to date${C_RST} — nothing to commit."
  else
    echo "${C_YEL}KAT updated.${C_RST}  Review 'git diff kat/SHA256SUMS' and commit kat/ together with your source change."
  fi
}

# Re-pin the outputs of the aes variant: write the SHA-256 of its .rsp files to
# kat/SHA256SUMS.aes. Nothing else in kat/ changes; its .req files must equal
# the committed ones (the DRBG seeds and messages do not depend on the build).
cmd_update_aes() {
  local name="${AES_SUMS_FILE##*/}" m old=""
  echo "==> re-pinning the outputs of 'aes' in kat/${name}"
  build_variant aes
  local out; out="$(generate_kat aes)" || die "a KAT binary failed; kat/SHA256SUMS.aes was not updated"
  for m in "${MODES[@]}"; do
    diff -q "${out}/${KAT_PREFIX}_${m}.req" "${KAT_DIR}/${KAT_PREFIX}_${m}.req" >/dev/null 2>&1 ||
      die "aes/${m}.req differs from kat/${KAT_PREFIX}_${m}.req; kat/${name} was not updated"
  done
  [ -f "$AES_SUMS_FILE" ] && old="$(cat "$AES_SUMS_FILE")"
  ( cd "$out" && sha256sum ${KAT_PREFIX}_*.rsp ) > "$AES_SUMS_FILE"
  echo "==> wrote kat/${name}"
  if [ "$(cat "$AES_SUMS_FILE")" = "$old" ]; then
    echo "${C_GRN}AES pin already up to date${C_RST} — nothing to commit."
  else
    echo "${C_YEL}AES pin updated.${C_RST}  Review 'git diff kat/${name}' and commit it together with your source change."
  fi
}

cmd_list() {
  echo "scheme : ${SCHEME}"
  echo "modes  : ${MODES[*]}"
  echo "kat dir: ${KAT_DIR}"
  echo ""
  printf "%-8s %-28s %s\n" "variant" "implementation" "CPU support"
  for v in ref avx2 avx512 aes simd128; do
    if ! impl_present "$v"; then s="not in this tree"
    elif cpu_supports "$v"; then s="${C_GRN}yes${C_RST}"; else s="${C_RED}no${C_RST}"; fi
    printf "%-8s %-28s %b\n" "$v" "$(impl_dir_for "$v")" "$s"
  done
}

main() {
  local cmd="${1:-check}"; shift || true
  case "$cmd" in
    check)  cmd_check "$@" ;;
    update) cmd_update "$@" ;;
    list)   cmd_list ;;
    -h|--help|help) sed -n '2,40p' "${BASH_SOURCE[0]}" | sed 's/^## \{0,1\}//' ;;
    *) die "unknown command: ${cmd} (expected check|update|list)" ;;
  esac
}
main "$@"
