#!/usr/bin/env bash
# wpkg - unified package manager for WSL/Linux: tries winget.exe (via WSL interop)
# first and falls back to the local Linux package manager (pacman, dnf, apt-get,
# zypper, apk).
set -euo pipefail

SCRIPT_DIR="$(cd -- "$(dirname -- "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
MANIFEST="$SCRIPT_DIR/packages.tsv"
[[ -f $MANIFEST ]] || MANIFEST="$HOME/.config/omarchy-setup/packages.tsv"

DRY_RUN=0
WSL_ONLY=0
WINGET_ONLY=0
EXACT=0
FORCE=0

usage() {
  cat <<'EOF'
wpkg - winget.exe with automatic WSL/Linux fallback

Usage:
  wpkg install [flags] <pkg...>   Install via winget.exe; fall back to Linux pm
  wpkg search  [flags] <query>    Search winget.exe and Linux pm
  wpkg update  [flags] [pkg]      Upgrade winget.exe and Linux pm packages
  wpkg remove  [flags] <pkg...>   Uninstall from winget.exe or Linux pm
  wpkg which   [flags] <pkg>      Show whether <pkg> resolves to winget or wsl

Flags:
  --dry-run      Print commands without executing them
  --wsl-only     Skip winget.exe and use Linux package manager directly
  --winget-only  Do not fall back to Linux package manager
  --exact        Exact match in winget.exe search
  --force        Reinstall even if already installed
  -h, --help     Show this help
EOF
}

args=()
while (($#)); do
  case "$1" in
    --dry-run) DRY_RUN=1 ;;
    --wsl-only) WSL_ONLY=1 ;;
    --winget-only) WINGET_ONLY=1 ;;
    --exact) EXACT=1 ;;
    --force) FORCE=1 ;;
    -h|--help) usage; exit 0 ;;
    --) shift; args+=("$@"); break ;;
    *) args+=("$1") ;;
  esac
  shift
done

(( WSL_ONLY && WINGET_ONLY )) && { echo "Cannot combine --wsl-only and --winget-only." >&2; exit 2; }
(( ${#args[@]} )) || { usage; exit 2; }

CMD="${args[0]}"
TARGETS=("${args[@]:1}")

detect_pm() {
  for pm in pacman dnf apt-get zypper apk; do
    if command -v "$pm" >/dev/null 2>&1; then
      printf '%s' "${pm%-get}"
      return 0
    fi
  done
  return 1
}

resolve_pkg() {
  local name=$1 key
  key=$(printf '%s' "$name" | tr '[:upper:]' '[:lower:]')
  WINGET_ID=$name
  WSL_PKG=$name
  [[ -f $MANIFEST ]] || return 0
  local alias wid wpkg _rest
  while IFS=$'\t' read -r alias wid wpkg _rest; do
    [[ -z $alias || $alias == \#* ]] && continue
    if [[ $(printf '%s' "$alias" | tr '[:upper:]' '[:lower:]') == "$key" ]]; then
      [[ $wid == "-" ]] && WINGET_ID="" || WINGET_ID=$wid
      [[ $wpkg == "-" ]] && WSL_PKG="" || WSL_PKG=$wpkg
      return 0
    fi
  done <"$MANIFEST"
}

winget_installed() {
  local id=$1
  [[ -n $id ]] || return 1
  command -v winget.exe >/dev/null 2>&1 || return 1
  winget.exe list --id "$id" --exact --accept-source-agreements 2>/dev/null | grep -Fq "$id"
}

linux_installed() {
  local pkg=$1 pm
  pm=$(detect_pm) || return 1
  case "$pm" in
    pacman) pacman -Q "$pkg" >/dev/null 2>&1 ;;
    dnf|zypper) rpm -q "$pkg" >/dev/null 2>&1 ;;
    apt) dpkg-query -W -f='${Status}' "$pkg" 2>/dev/null | grep -q 'install ok installed' ;;
    apk) apk info -e "$pkg" >/dev/null 2>&1 ;;
    *) return 1 ;;
  esac
}

winget_has() {
  local id=$1
  [[ -n $id ]] || return 1
  command -v winget.exe >/dev/null 2>&1 || return 1
  if winget.exe search --id "$id" --exact --accept-source-agreements 2>/dev/null | grep -Fq "$id"; then
    return 0
  fi
  if (( ! EXACT )); then
    if winget.exe search --name "$id" --exact --accept-source-agreements 2>/dev/null | grep -Fq "$id"; then
      return 0
    fi
  fi
  return 1
}

run_cmd() {
  if (( DRY_RUN )); then
    printf '[dry-run]'
    printf ' %q' "$@"
    printf '\n'
    return 0
  fi
  "$@"
}

linux_install() {
  local pkg=$1 pm
  pm=$(detect_pm) || { echo "No supported Linux package manager found for '$pkg'." >&2; return 1; }
  echo "[wpkg] WSL/Linux ($pm) -> $pkg"
  case "$pm" in
    pacman) run_cmd sudo pacman -S --needed "$pkg" ;;
    dnf)    run_cmd sudo dnf install -y "$pkg" ;;
    apt)    run_cmd sudo apt-get update && run_cmd sudo apt-get install -y "$pkg" ;;
    zypper) run_cmd sudo zypper install -y "$pkg" ;;
    apk)    run_cmd sudo apk add "$pkg" ;;
  esac
}

linux_remove() {
  local pkg=$1 pm
  pm=$(detect_pm) || { echo "No supported Linux package manager found for '$pkg'." >&2; return 1; }
  case "$pm" in
    pacman) run_cmd sudo pacman -Rns "$pkg" ;;
    dnf)    run_cmd sudo dnf remove -y "$pkg" ;;
    apt)    run_cmd sudo apt-get remove -y "$pkg" ;;
    zypper) run_cmd sudo zypper remove -y "$pkg" ;;
    apk)    run_cmd sudo apk del "$pkg" ;;
  esac
}

rc=0
case "$CMD" in
  which)
    (( ${#TARGETS[@]} == 1 )) || { echo "Usage: wpkg which <pkg>" >&2; exit 2; }
    resolve_pkg "${TARGETS[0]}"
    if (( ! WSL_ONLY )) && winget_has "$WINGET_ID"; then
      echo "winget:$WINGET_ID"
    elif (( ! WINGET_ONLY )) && [[ -n $WSL_PKG ]] && detect_pm >/dev/null; then
      echo "wsl:$WSL_PKG"
    else
      echo "Not found: ${TARGETS[0]}" >&2
      exit 1
    fi
    ;;
  install)
    (( ${#TARGETS[@]} )) || { echo "Usage: wpkg install <pkg...>" >&2; exit 2; }
    for name in "${TARGETS[@]}"; do
      resolve_pkg "$name"
      if (( ! FORCE )); then
        if (( ! WSL_ONLY )) && winget_installed "$WINGET_ID"; then
          echo "[skip] Already installed via winget: $WINGET_ID"
          continue
        fi
        if (( ! WINGET_ONLY )) && [[ -n $WSL_PKG ]] && linux_installed "$WSL_PKG"; then
          echo "[skip] Already installed in WSL/Linux: $WSL_PKG"
          continue
        fi
      fi
      if (( ! WSL_ONLY )) && winget_has "$WINGET_ID"; then
        echo "[wpkg] winget -> $WINGET_ID"
        run_cmd winget.exe install --id "$WINGET_ID" --exact --accept-package-agreements --accept-source-agreements || rc=$?
      elif (( WINGET_ONLY )); then
        echo "[wpkg] Not found in winget (--winget-only): $name" >&2
        rc=1
      elif [[ -n $WSL_PKG ]]; then
        echo "[wpkg] Not found in winget, falling back to WSL/Linux: $WSL_PKG"
        linux_install "$WSL_PKG" || rc=$?
      else
        echo "[wpkg] No winget match and no WSL fallback for: $name" >&2
        rc=1
      fi
    done
    ;;
  remove)
    (( ${#TARGETS[@]} )) || { echo "Usage: wpkg remove <pkg...>" >&2; exit 2; }
    for name in "${TARGETS[@]}"; do
      resolve_pkg "$name"
      if (( ! WSL_ONLY )) && [[ -n $WINGET_ID ]] && command -v winget.exe >/dev/null 2>&1; then
        run_cmd winget.exe uninstall --id "$WINGET_ID" --exact --accept-source-agreements && continue
      fi
      if (( ! WINGET_ONLY )) && [[ -n $WSL_PKG ]]; then
        linux_remove "$WSL_PKG" || rc=$?
      fi
    done
    ;;
  search)
    (( ${#TARGETS[@]} )) || { echo "Usage: wpkg search <query>" >&2; exit 2; }
    q="${TARGETS[*]}"
    if (( ! WSL_ONLY )) && command -v winget.exe >/dev/null 2>&1; then
      echo "=== winget ==="
      sargs=(search "$q" --accept-source-agreements)
      (( EXACT )) && sargs+=(--exact)
      run_cmd winget.exe "${sargs[@]}" || true
    fi
    if (( ! WINGET_ONLY )) && pm=$(detect_pm); then
      echo "=== WSL/Linux ($pm) ==="
      case "$pm" in
        pacman) run_cmd pacman -Ss "$q" || true ;;
        dnf)    run_cmd dnf search "$q" || true ;;
        apt)    run_cmd apt-cache search "$q" || true ;;
        zypper) run_cmd zypper search "$q" || true ;;
        apk)    run_cmd apk search "$q" || true ;;
      esac
    fi
    ;;
  update)
    if (( ! WSL_ONLY )) && command -v winget.exe >/dev/null 2>&1; then
      echo "=== winget upgrade ==="
      run_cmd winget.exe upgrade --all --accept-package-agreements --accept-source-agreements || rc=$?
    fi
    if (( ! WINGET_ONLY )) && pm=$(detect_pm); then
      echo "=== WSL/Linux ($pm) upgrade ==="
      case "$pm" in
        pacman) run_cmd sudo pacman -Syu || rc=$? ;;
        dnf)    run_cmd sudo dnf upgrade -y || rc=$? ;;
        apt)    run_cmd sudo apt-get update && run_cmd sudo apt-get upgrade -y || rc=$? ;;
        zypper) run_cmd sudo zypper update -y || rc=$? ;;
        apk)    run_cmd sudo apk update && run_cmd sudo apk upgrade || rc=$? ;;
      esac
    fi
    ;;
  *)
    echo "Unknown command: $CMD" >&2
    usage
    exit 2
    ;;
esac
exit "$rc"
