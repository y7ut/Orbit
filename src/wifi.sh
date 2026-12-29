#!/bin/sh
# Explicit saved-network session or temporary manual lyric lookup.
# for this request only; never reconfigure an existing network session.
set -eu
umask 077
test -s /usr/data/wpa_supplicant.conf || exit 6
if pidof wpa_supplicant udhcpc >/dev/null || ip -4 route show | grep -q '^default'; then exit 6; fi
if ip -4 addr show wlan0 | grep -q 'inet '; then exit 6; fi
flags=$(cat /sys/class/net/wlan0/flags)
test $((flags & 1)) -eq 0 || exit 6
tmp=$(mktemp -d /tmp/orbit-net.XXXXXX)
if test -f /etc/resolv.conf; then cp /etc/resolv.conf "$tmp/dns"; fi
wpid=
lease=
cleanup(){
 trap - EXIT INT TERM HUP
 set +e
 if test -n "$wpid"; then
   kill -TERM "$wpid" 2>/dev/null
   wait "$wpid" 2>/dev/null
 fi
 if test -n "$lease"; then
   /sbin/ifconfig wlan0 0.0.0.0
   if test -f "$tmp/dns"; then cat "$tmp/dns" >/etc/resolv.conf
   elif test "$(readlink /etc/resolv.conf)" = ../tmp/resolv.conf; then rm -f /tmp/resolv.conf; fi
 fi
 /sbin/ifconfig wlan0 down
 rm -f "$tmp/dns"
 rmdir "$tmp"
}
trap cleanup EXIT
trap 'exit 6' INT TERM HUP
/sbin/ifconfig wlan0 up || exit 6
/usr/sbin/wpa_supplicant -i wlan0 -c /usr/data/wpa_supplicant.conf >/dev/null 2>&1 &
wpid=$!
i=0
while test "$(cat /sys/class/net/wlan0/operstate)" != up; do
 kill -0 "$wpid" 2>/dev/null || exit 6
 i=$((i+1))
 test "$i" -lt 16 || exit 6
 sleep 1
done
lease=y
/sbin/udhcpc -n -f -q -i wlan0 -t 4 -T 2 >/dev/null 2>&1 || exit 6
if test "${1:-}" = --hold; then
 while kill -0 "$wpid" 2>/dev/null; do sleep 1; done
 exit 6
fi
/usr/bin/curl "$@"
