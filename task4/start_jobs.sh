#!/usr/bin/env bash
set -e
set -u
THREAD_COUNTS=(2 4 8 16 24 32 64 128 256)

# mpic++ -Wall -O3 main.cpp -o task4
sbatch -p main -n1 ./run.sh serial
for THREAD_COUNT in "${THREAD_COUNTS[@]}"
do
    sbatch -p main -n$THREAD_COUNT ./run.sh parallel $THREAD_COUNT
done
