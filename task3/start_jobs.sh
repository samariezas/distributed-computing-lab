#!/usr/bin/env bash
set -e
set -u
STRING_LENGTHS=(8192 16384 32768 65536)
THREAD_COUNTS=(2 4 8 16 32 48)
BATCH_SIZES=(64 128 256 512 1024)

g++ -fopenmp -Wall -O3 main.cpp -o task3
for STR_LENGTH in "${STRING_LENGTHS[@]}"
do
    sbatch -p main -n1 ./run.sh serial $STR_LENGTH
    for THREAD_COUNT in "${THREAD_COUNTS[@]}"
    do
        for BATCH_SIZE in "${BATCH_SIZES[@]}"
        do
            sbatch -p main -n$THREAD_COUNT ./run.sh parallel $STR_LENGTH $THREAD_COUNT $BATCH_SIZE
        done
    done
done
