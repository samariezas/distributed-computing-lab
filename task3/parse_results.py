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

expected_checksum = None

supported_types = ['Serial', 'Parallel']
dir_to_parse = sys.argv[1]
for fname in os.listdir(dir_to_parse):
    full_fname = os.path.join(dir_to_parse, fname)
    if os.path.isfile(full_fname):
        with open(full_fname, 'r') as f:
            lines = f.readlines()
            checksum_line = lines[0].strip()
            run_info_line = lines[1].strip()
            run_results = lines[2:]
            checksum = checksum_line.split(': ')[1]
            assert expected_checksum is None or expected_checksum == checksum
            expected_checksum = checksum
            run_info = run_info_line.split(' ')
            run_type = run_info[0]
            if run_type not in supported_types:
                print(f'W: unknown run type {run_type}')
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
                    assert lcs_results[lcs_key] == lcs_value
                results.append((lcs_value, time))
            final_time = sum(i[1] for i in results) / len(results)
            all_results.append(RunResult(
                is_parallel=(run_type=='Parallel'),
                string_length=run_params['Len'],
                time=final_time,
                batch_size=run_params.get('BatchSize', None),
                thread_count=run_params.get('Threads', None)
            ))

print('Checksum:', expected_checksum)
non_parallel = sorted([i for i in all_results if not i.is_parallel], key=lambda i: i.string_length)

batch_size = 1024
s = next(i.time for i in non_parallel if i.string_length == 64*1024)
S = sorted([i for i in all_results if i.is_parallel and i.string_length == 64*1024 and i.batch_size == batch_size], key=lambda i: i.thread_count)
S = [(i.thread_count, s / i.time) for i in S]
print(S)
# speedup_chart = list((a.string_length) for a, b in zip(
#     sorted([i for i in all_results if i.batch_size == 512 and i.string_length == 64*1024], key=lambda i: i.string_length),
#     non_parallel,
#     strict=True
# ))
