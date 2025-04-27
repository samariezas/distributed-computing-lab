#!/usr/bin/env bash
set -e
set -u
THREAD_COUNTS=(2 4 8 16 32 48)

g++ -fopenmp -Wall -O3 main.cpp -o task3
sbatch -p main -N1 -n$THREAD_COUNT ./run.sh parallel $STR_LENGTH $THREAD_COUNT
for THREAD_COUNT in "${THREAD_COUNTS[@]}"
do
    sbatch -p main -N1 -n$THREAD_COUNT ./run.sh parallel $STR_LENGTH $THREAD_COUNT
done
