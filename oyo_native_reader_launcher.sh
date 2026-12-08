#!/bin/sh
# OYO FastReader v7.6: bounded, one-shot opt-in test with QBookApp fallback.
# Intentionally writes no system partitions or firmware data.
mounted=0
if /bin/mount -t vfat -o noatime /dev/mmcblk1p1 /mnt/mmc1p1 >/dev/null 2>&1; then
    mounted=1
fi
# The test must never run unless we can consume its one-shot marker.
# If the SD card is missing, read-only or removed, use QBookApp instead.
if [ "$mounted" != 1 ] || ! /bin/mv /mnt/mmc1p1/OYO_NATIVE_TEST_76 /mnt/mmc1p1/OYO_NATIVE_USED_76 >/dev/null 2>&1; then
    : > /tmp/oyo_safe_mode
    if [ "$mounted" = 1 ]; then /bin/umount /mnt/mmc1p1 >/dev/null 2>&1; fi
    . /usr/local/qisda/bin/QBookApp.sh
    exit $?
fi
/bin/sync
LOG=/tmp/oyo_native_session.log
{
    echo 'OYO FastReader v7.6 bounded hardware test'
    echo 'Touch and display are being tested; result is not assumed to be visible.'
} > "$LOG"
/usr/local/sbin/oyo_fastreader_arm >> "$LOG" 2>&1 &
reader_pid=$!
(
    /bin/sleep 25
    echo 'WATCHDOG: time limit reached; terminating native reader for QBookApp fallback.' >> "$LOG"
    /bin/kill -9 "$reader_pid" 2>/dev/null
) &
watchdog_pid=$!
wait "$reader_pid"
status=$?
/bin/kill "$watchdog_pid" 2>/dev/null
{
    echo "Native reader exit status: $status"
    echo 'Restarting original QBookApp in safe mode.'
} >> "$LOG"
# This marker forces QBookApp to use its original fonts/priority on fallback.
: > /tmp/oyo_safe_mode
if [ "$mounted" = 1 ]; then
    /bin/cp "$LOG" /mnt/mmc1p1/OYO_NATIVE_LOG.TXT 2>/dev/null
    /bin/sync
    /bin/umount /mnt/mmc1p1 >/dev/null 2>&1
elif [ -d /rwdata ]; then
    /bin/cp "$LOG" /rwdata/OYO_NATIVE_LOG.TXT 2>/dev/null
fi
. /usr/local/qisda/bin/QBookApp.sh
