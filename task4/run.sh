#!/usr/bin/env bash
set -u
module use /scratch/lustre/spack/modules/linux-ubuntu22.04-cascadelake
module load openmpi
STRING_LENGTHS=(256 512 1024 2048 4096 8192 16384 32768 65536 131072)
BATCH_SIZES=(64 128 256 512 1024 2048 4096 8192)

TYPE="$1"

for STR_LENGTH in "${STRING_LENGTHS[@]}"
do
    if [ "${TYPE}" = "serial" ]
    then
        echo -n "Binary checksum: "
        sha1sum ./task4 | cut -d ' ' -f 1
        ./task4 ${TYPE} ${STR_LENGTH}
    else
        THREAD_COUNT="$2"
        for BATCH_SIZE in "${BATCH_SIZES[@]}"
        do
            echo -n "Binary checksum: "
            sha1sum ./task4 | cut -d ' ' -f 1
            mpirun -np ${THREAD_COUNT} ./task4 ${TYPE} ${STR_LENGTH} ${BATCH_SIZE}
        done
    fi
done
