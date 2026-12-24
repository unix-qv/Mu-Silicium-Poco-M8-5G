#!/bin/sh
# kunzite-check.sh: run inside Linux on the phone. Read-only, writes nothing except the report.
# Usage: sh kunzite-check.sh   (run as root for best results)
OUT=${1:-kunzite-report.md}
res=""
add(){ res="$res| $1 | $2 | $3 |\n"; }
has(){ command -v "$1" >/dev/null 2>&1; }
cnt(){ ls $1 2>/dev/null | wc -l; }

# Display
if [ -e /dev/fb0 ] || [ "$(cnt '/sys/class/drm/card*-*')" -gt 0 ]; then
  add Display "✅" "$(cat /sys/class/graphics/fb0/virtual_size 2>/dev/null)"
else add Display "❌" "no fb0/drm"; fi

# Touchscreen
t=$(grep -il -E 'touch|goodix|focaltech|fts|gt9' /sys/class/input/input*/name 2>/dev/null | head -1)
if [ -n "$t" ]; then add Touchscreen "✅" "$(cat $t)"; else add Touchscreen "❌" "no touch input device"; fi

# USB
if [ "$(cnt '/sys/class/udc/*')" -gt 0 ]; then u="device(UDC: $(ls /sys/class/udc | head -1))"; else u=""; fi
if [ "$(cnt '/sys/bus/usb/devices/*')" -gt 0 ]; then u="$u host(bus present)"; fi
if ip -o link 2>/dev/null | grep -qE 'usb|rndis|ncm'; then u="$u net-gadget"; fi
[ -n "$u" ] && add "USB" "✅" "$u" || add "USB" "❌" "no UDC/host"

# Wi-Fi
if [ "$(cnt '/sys/class/net/wl*')" -gt 0 ] || [ -d /sys/class/ieee80211 ] && [ "$(cnt '/sys/class/ieee80211/*')" -gt 0 ]; then
  add "Wi-Fi" "✅" "$(ls /sys/class/ieee80211 2>/dev/null | head -1)"; else add "Wi-Fi" "❌" "no wlan"; fi

# Bluetooth
if [ "$(cnt '/sys/class/bluetooth/*')" -gt 0 ]; then add Bluetooth "✅" "$(ls /sys/class/bluetooth | head -1)"; else add Bluetooth "❌" "no hci"; fi

# Audio
if [ -r /proc/asound/cards ] && grep -q '\[' /proc/asound/cards; then add Audio "✅" "$(head -1 /proc/asound/cards | sed 's/^ *//')"; else add Audio "❌" "no ALSA card"; fi

# Cameras
if [ "$(cnt '/dev/video*')" -gt 0 ] || [ "$(cnt '/dev/media*')" -gt 0 ]; then add Cameras "✅" "$(cnt '/dev/video*') video nodes"; else add Cameras "❌" "no v4l2"; fi

# Modem
if [ "$(cnt '/dev/wwan*')" -gt 0 ] || [ "$(cnt '/dev/cdc-wdm*')" -gt 0 ] || [ "$(cnt '/dev/rpmsg*')" -gt 0 ] || [ "$(cnt '/dev/smd*')" -gt 0 ]; then add "Modem / SIM" "⚠️" "modem node present, untested"; else add "Modem / SIM" "❌" "no modem node"; fi

# GPU
if [ -e /dev/kgsl-3d0 ]; then g="kgsl"; elif [ "$(cnt '/dev/dri/render*')" -gt 0 ]; then g="drm render node"; fi
[ -n "$g" ] && add GPU "✅" "$g" || add GPU "❌" "no GPU node (software render)"

# Storage
st=$(lsblk -dno NAME,SIZE 2>/dev/null | grep -E 'sd|mmc|nvme' | tr '\n' ' ')
[ -n "$st" ] && add "Internal Storage" "✅" "$st" || add "Internal Storage" "❌" "no block device"

# Battery / Charging
b=$(ls /sys/class/power_supply 2>/dev/null | tr '\n' ' ')
[ -n "$b" ] && add Battery "✅" "$b" || add Battery "❌" "none"

# Sensors, thermal, CPU
add CPU "✅" "$(nproc 2>/dev/null) cores, $(uname -m)"
[ "$(cnt '/sys/class/thermal/thermal_zone*')" -gt 0 ] && add Thermal "✅" "$(cnt '/sys/class/thermal/thermal_zone*') zones" || add Thermal "❌" "none"
[ "$(cnt '/sys/class/backlight/*')" -gt 0 ] && add Backlight "✅" "$(ls /sys/class/backlight | head -1)" || add Backlight "❌" "none"
[ "$(cnt '/sys/class/leds/*')" -gt 0 ] && add LEDs/Torch "✅" "$(cnt '/sys/class/leds/*') leds" || add LEDs/Torch "❌" "none"
[ "$(cnt '/sys/bus/iio/devices/*')" -gt 0 ] && add Sensors "✅" "$(cnt '/sys/bus/iio/devices/*') iio" || add Sensors "❌" "none"

{
echo "# kunzite Linux check"
echo
echo "- Kernel: $(uname -r)"
echo "- OS: $(. /etc/os-release 2>/dev/null; echo $PRETTY_NAME)"
echo "- Date: $(date -u +%F)"
echo
echo "| Feature | State | Info |"
echo "|:--|:-:|:--|"
printf "$res"
echo
echo "Note: ✅ means the device node exists, not that it was functionally tested."
} > "$OUT"
cat "$OUT"