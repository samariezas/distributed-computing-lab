import sys
import os
import os.path
from typing import Optional, List
from dataclasses import dataclass

@dataclass
class RunResult:
    is_parallel: bool
    string_length: int
    time: float
    batch_size: Optional[int]
    thread_count: Optional[int]

lcs_results = dict()
all_results: List[RunResult] = []

all_checksum_lines = set()

supported_types = ['Serial', 'Parallel']
dir_to_parse = sys.argv[1]

def split_by_checksum(lines):
    result = []
    checksum_lines = set()
    current = []
    for l in lines:
        if l.startswith('Binary checksum'):
            checksum_lines.add(l.strip())
            if current:
                result.append(current)
            current = []
        else:
            current.append(l)

    if current:
        result.append(current)

    return checksum_lines, result

for fname in os.listdir(dir_to_parse):
    full_fname = os.path.join(dir_to_parse, fname)
    if os.path.isfile(full_fname):
        with open(full_fname, 'r') as f:
            lines = [l for l in f.readlines() if not l.startswith('Skipping ')]
            checksum_lines, split = split_by_checksum(lines)
            all_checksum_lines.update(checksum_lines)
            for lines in split:
                run_info_line = lines[0].strip()
                run_results = lines[1:]
                run_info = run_info_line.split(' ')
                run_type = run_info[0]
                if not run_results:
                    print(f'W: skipping {full_fname}')
                    continue
                if not run_results[0].startswith('LCS'):
                    print(f'W: weird line {run_results[0].strip()}')
                    continue
                run_params = {j[0]: int(j[1]) for j in (i.split('=') for i in run_info[1:])}
                results = []
                lcs_key = (run_params['Len'], run_params['Seed'], run_params['CharCount'])
                for r in run_results:
                    pieces = r.split()
                    lcs_value, time = int(pieces[1]), float(pieces[3]) 
                    if lcs_key not in lcs_results:
                        lcs_results[lcs_key] = lcs_value
                    else:
                        if lcs_results[lcs_key] != lcs_value:
                            print('Bad result', fname, lcs_key, lcs_value)
                            # assert False
                    results.append(time)
                final_time = sum(sorted(results)[1:-1]) / (len(results) - 2)
                all_results.append(RunResult(
                    is_parallel=(run_type=='Parallel'),
                    string_length=run_params['Len'],
                    time=final_time,
                    batch_size=run_params.get('BatchSize', None),
                    thread_count=run_params.get('Threads', None)
                ))

print(all_checksum_lines)
assert len(all_checksum_lines) == 1
print(list(all_checksum_lines)[0])

non_parallel = {
    i.string_length: i.time for i in all_results if not i.is_parallel
}

def generate_threads(batch_size, string_length):
    serial_time = non_parallel[string_length]
    S = sorted([i for i in all_results if i.is_parallel and i.string_length == string_length and i.batch_size == batch_size], key=lambda i: i.thread_count)
    return [(i.thread_count, serial_time / i.time) for i in S]

def generate_batch(thread_count, string_length):
    serial_time = non_parallel[string_length]
    S = sorted([i for i in all_results if i.is_parallel and i.string_length == string_length and i.thread_count == thread_count], key=lambda i: i.batch_size)
    return [(i.batch_size, serial_time / i.time) for i in S]

def generate_len(batch_size, thread_count):
    S = sorted([i for i in all_results if i.is_parallel and i.batch_size == batch_size and i.thread_count == thread_count], key=lambda i: i.string_length)
    return [(i.string_length, non_parallel[i.string_length] / i.time) for i in S]

import subprocess

def generate_text(fname, vals, titles=None, xlabel=None, ylabel=None, keyloc=None, logscale=None, outloc=None):
    retval = []
    if xlabel is not None:
        retval.append(f"set xlabel '{xlabel}'")
    if ylabel is not None:
        retval.append(f"set ylabel '{ylabel}'")
    if outloc is not None:
        retval.append('set terminal pdf size 5, 3.5 color')
        retval.append(f"set output '{os.path.join(outloc, fname)}'")
    if keyloc is not None:
        retval.append(f'set key {keyloc}')
    if logscale is not None:
        retval.append(f'set logscale {logscale} 2')
    if titles is None:
        titles = [f'line{i+1}' for i in range(len(vals))]
    assert len(titles) == len(vals)
    retval.append(f"plot [] [0:] " + ', '.join(f"'-' with linespoints lw 2 title '{i}'" for i in titles))
    for v in vals:
        retval.extend(f'{a} {b}' for a, b in v)
        retval.append('e')
    print(retval)
    return '\n'.join(retval).encode()

outloc = './pytex'

subprocess.run(['gnuplot', '-persist'], input=generate_text('plot1.pdf',
        [
            generate_threads(128, 16*1024),
            generate_threads(128, 32*1024),
            generate_threads(128, 64*1024),
            generate_threads(128, 128*1024),
        ], titles=['16 384 simbolių', '32 768 simbolių', '65 536 simbolių', '131 072 simbolių'],
        keyloc='bottom right', outloc=outloc,
        xlabel='Branduolių skaičius', ylabel='Spartinimas'
    )
)
subprocess.run(['gnuplot', '-persist'], input=generate_text('plot2.pdf',
    [
        generate_batch(2,  64*1024),
        generate_batch(4,  64*1024),
        generate_batch(8,  64*1024),
        generate_batch(16, 64*1024),
        generate_batch(32, 64*1024),
        generate_batch(64, 64*1024),
        generate_batch(128, 64*1024),
        generate_batch(256, 64*1024),
    ], titles=['2 branduoliai', '4 branduoliai', '8 branduoliai', '16 branduolių',
               '32 branduoliai', '64 branduoliai', '128 branduoliai', '256 branduoliai'], logscale='x', outloc=outloc, keyloc='top right',
        xlabel='Grūdo dydis', ylabel='Spartinimas'
))
subprocess.run(['gnuplot', '-persist'], input=generate_text('plot3.pdf',
    [
        generate_len(64,  128),
        generate_len(128, 128),
        generate_len(256, 128),
        generate_len(512, 128),
    ], titles=['Grūdo dydis 64', 'Grūdo dydis 128', 'Grūdo dydis 256', 'Grūdo dydis 512'], logscale='x', outloc=outloc, keyloc='bottom right',
    xlabel='Simbolių eilutės ilgis', ylabel='Spartinimas'
))

