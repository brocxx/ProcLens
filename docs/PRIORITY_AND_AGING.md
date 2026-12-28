# Priority Scheduling and Aging

Priority values use the project convention that larger numbers mean higher priority. The simulator supports preemptive and non-preemptive priority scheduling.

When aging is enabled, a waiting process receives an effective priority improvement every configured aging interval:

```text
effective_priority = min(9, base_priority + floor(wait_time / aging_interval) * aging_amount)
```

The base priority is never modified. This makes the result deterministic and keeps observed priority separate from the simulated effective priority. The normalized range is 0-9, with 9 highest.

Captured Windows priority classes use fixed ranks from idle (0) through realtime (9). Captured macOS nice values are clamped to -20 through 19 and scaled in reverse, so a lower nice value maps to a higher simulated priority. Synthetic workloads already use the normalized 0-9 range.

A process is flagged as starved when its waiting time exceeds five times the workload's average burst by default. The result reports the number of flagged jobs so the UI can compare priority scheduling with and without aging.

