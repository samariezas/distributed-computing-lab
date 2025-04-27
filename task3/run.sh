#!/usr/bin/env bash
echo -n "Binary checksum: "
sha1sum ./task3 | cut -d ' ' -f 1
./task3 $@
