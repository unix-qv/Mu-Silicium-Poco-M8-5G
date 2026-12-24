#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
fail(){ echo "$*" >&2; exit 1; }
if command -v sha256sum >/dev/null; then sha256sum -c SHA256SUMS
elif command -v shasum >/dev/null; then shasum -a 256 -c SHA256SUMS
else fail "Install sha256sum or shasum"; fi
case "$#" in 0) ;; 1) [[ "$1" == --check ]] && exit 0 || fail "Usage: bash boot.sh [--check]" ;; *) fail "Unexpected arguments" ;; esac
fb=fastboot
if [[ -x ./platform-tools/fastboot ]]; then fb=./platform-tools/fastboot; fi
command -v "$fb" >/dev/null || fail "Install Android SDK Platform-Tools"
device(){
 local lines
 lines=$("$fb" devices) || return 1
 printf '%s\n' "$lines" | awk 'NF{gsub(/\r/,""); if(NF!=2 || $2!="fastboot" || $1!~/^[A-Za-z0-9._?-]+$/ || ++n>1){print "Expected one fastboot device" > "/dev/stderr";exit 1} print $1}'
}
check(){
 local value
 value=$("$fb" -s "$1" getvar "$2" 2>&1) || fail "$value"
 grep -Eq "^(\(bootloader\)[[:space:]]*)?$2:[[:space:]]*$3[[:space:]]*$" <<< "$value" || fail "Unexpected $2: $value"
}
exec > >(tee boot.log) 2>&1
id=$(device)
[[ -n "$id" ]] || fail "Connect POCO in bootloader fastboot."
t=KZEFIRAM01
if [[ "$id" != "$t" && "$id" != *"?"* ]]; then
check "$id" product kunzite
check "$id" is-userspace no
"$fb" -s "$id" boot kunzite-gic-access.img
fi
echo "Waiting for KZEFIRAM01. If stuck, reconnect USB once."
for ((i=0;i<120;i++)); do
 current=$(device)
 echo "USB: $current"
 [[ "$current" == "$t" ]] && break
 sleep 0.5
done
[[ "$current" == "$t" ]] || fail "RAM receiver timeout. Check USB permissions."
check "$t" product kunzite-efi-ram
"$fb" -s "$t" oem reserve-framebuffer
info=$("$fb" -s "$t" getvar fb-start-memory 2>&1) || fail "$info"
grep -Eq '(^|[^[:alnum:]_])type=00([^[:alnum:]_]|$)' <<< "$info" || fail "Framebuffer reservation failed"
"$fb" -s "$t" stage mu.efi
"$fb" -s "$t" oem run
echo "RAM launch accepted. Wait for CMD on the phone."
