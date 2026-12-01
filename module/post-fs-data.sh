#!/system/bin/sh
MODDIR=${0%/*}
[ "$MODDIR" = "$0" ] && MODDIR=.
# persist pstore scene into /data/adb/panic_logger.d
DIR=/data/adb/panic_logger.d
mkdir -p "$DIR" 2>/dev/null
for f in /sys/fs/pstore/console-ramoops* /sys/fs/pstore/dmesg-ramoops*; do
    [ -s "$f" ] || continue
    cp "$f" "$DIR/$(basename "$f")-$(date +%Y%m%d-%H%M%S)" 2>/dev/null
done
sync
