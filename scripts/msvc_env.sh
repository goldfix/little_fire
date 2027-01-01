# Prepares the MSVC environment for Git Bash on Windows. Use: source scripts/msvc_env.sh
#
# cl is already in PATH in the development session, but LIB and INCLUDE come in Unix form
# (/d/...), which link.exe cannot read. This converts every entry to a Windows path.
# When passing /flags to cl from Git Bash, also run: export MSYS_NO_PATHCONV=1

_win_list() {
    local out="" entry IFS=';'
    for entry in $1; do
        [ -z "$entry" ] && continue
        out="${out:+$out;}$(cygpath -w "$entry")"
    done
    printf '%s' "$out"
}
if [ -n "${LIB:-}" ];     then export LIB="$(_win_list "$LIB")"; fi
if [ -n "${INCLUDE:-}" ]; then export INCLUDE="$(_win_list "$INCLUDE")"; fi
unset -f _win_list
