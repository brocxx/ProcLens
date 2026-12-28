# Priority Scheduling and Aging

Priority values use the project convention that larger numbers mean higher priority. The simulator supports preemptive and non-preemptive priority scheduling.

When aging is enabled, a waiting process receives an effective priority improvement every configured aging interval:

```text
effective_priority = min(9, base_priority + floor(wait_time / aging_interval) * aging_amount)
```

The base priority is never modified. This makes the result deterministic and keeps observed priority separate from the simulated effective priority. The normalized range is 0-9, with 9 highest.

A process is flagged as starved when its waiting time exceeds five times the workload's average burst by default. The result reports the number of flagged jobs so the UI can compare priority scheduling with and without aging.


### Windows snapshots

The collector reads the process base priority from Tool Help even when opening the process fails. The simulator maps typical Windows bases 4, 6, 8, 10, 13 and 24 to 1, 3, 5, 7, 8 and 9 respectively. Older CSV priority class flags use the same ordering. Unknown values default to 5.

For normal-class jobs only, the simulator favors short CPU bursts. CPU time gained between samples divided by elapsed time gives the share of one core. A positive share below 10% scores 6 and a share of at least 50% scores 4. Other cases, including zero activity and single samples, stay at 5. This heuristic leaves the observed priority unchanged.
