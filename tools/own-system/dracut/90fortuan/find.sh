#!/bin/sh
# fortuan.disk=<partition id>: exactly the disk this start came from, never another one with the same name
fdisk_id=$(getarg fortuan.disk=)
if [ -n "$fdisk_id" ]; then
  root="fortuan"; rootok=1
  wait_for_dev -n "/dev/disk/by-partuuid/$fdisk_id"
fi
