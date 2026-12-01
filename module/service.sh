#!/system/bin/sh
MODDIR=${0%/*}
[ "$MODDIR" = "$0" ] && MODDIR=.
mkdir -p /data/adb/panic_logger.d 2>/dev/null
# load the matching ko shipped in this module
if [ -f "$MODDIR/panic_logger.ko" ]; then
    insmod "$MODDIR/panic_logger.ko" period_sec=30 2>/dev/null || true
fi
