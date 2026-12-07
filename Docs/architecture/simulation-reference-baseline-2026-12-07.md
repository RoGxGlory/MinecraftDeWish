# Simulation Reference Baseline — 2026-12-07

Status: **Recorded baseline**  
Related: `Docs/architecture/adr-0020-deterministic-multicore-simulation.md`,
`Docs/architecture/minecraft-reference-porting-plan.md`

## Purpose

Record the first fixed scenario used to judge the deterministic simulation foundation before
gameplay timers are migrated. This baseline measures the existing legacy cadence and rendered
frame time; it does not yet prove scheduler cost isolation or per-instance timer equivalence.

## Environment

- Unreal Engine 5.8.2, CL 56702186, Development Editor/Game build.
- Windows 11, Intel Core i9-13980HX, 32 GB RAM.
- Standalone game, windowed 1280x720, real RHI, no sound.
- Map: `/Game/FirstPerson/Lvl_FirstPersonTest`.
- Scenario: fixed spawn, no player input, 120 seconds.

## Command

```powershell
& 'D:\Developpement\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'D:\Developpement\MinecraftDeWish\MinecraftDeWish.uproject' `
  -game '/Game/FirstPerson/Lvl_FirstPersonTest' `
  -windowed -resx=1280 -resy=720 -NoSplash -NoSound -Unattended -NoPause `
  -stdout -log -SimReference=stationary-120:120 -SimReferenceQuit
```

Output (local, ignored by Git):
`Saved/Profiling/SimulationReference-stationary-120-20261207-154823.csv`.

## Results

| Metric | Value |
| --- | ---: |
| Frames | 20,320 |
| Duration | 120.000 s |
| Frame mean | 5.809 ms |
| Frame p50 | 5.529 ms |
| Frame p95 | 6.599 ms |
| Frame p99 | 9.428 ms |
| Frame max | 400.000 ms |
| Final simulation tick | 2,354 |
| Effective cadence after startup | 19.98 Hz |
| Dropped wall time | 0.314 s |
| Scheduler pending / executed | 6 / 5,530 |
| Coalesced / deferred | 0 / 0 |

Startup accounts for the lower absolute tick count: the first fixed tick occurs at 2.391 s while
the world loads. From that point, 2,350 ticks span 117.609 s.

Only four frames exceed 50 ms:

- 400.0 ms at 2.391 s (startup);
- 108.3 ms at 2.543 s;
- 246.7 ms at 2.834 s;
- 336.6 ms at 95.273 s.

## Legacy cadence observed

Counts are aggregated over the whole run. They are not per-instance equivalence evidence.

| Path | Expected shadow executions | Observed legacy executions | Max observed gap |
| --- | ---: | ---: | ---: |
| World streaming | 2,354 | 2,360 | 4 ticks |
| Day/night | 1,177 | 1,180 | 4 ticks |
| Player vitals | 470 | 472 | 7 ticks |
| Mob spawner | 235 | 236 | 11 ticks |
| Mob update | 1,177 | 21,610 | 6 ticks |
| Mob sunlight | 117 | 2,155 | 20 ticks |

The mob rows aggregate every active mob per timer fire. They confirm the legacy timers are firing
far more often than the path-level expectation, which is expected while each mob owns its own
timers. Per-mob equivalence remains a later workstream.

## Migrated cadence comparison (2026-12-07)

Day/night and player vitals now have a scheduler-owned path, guarded by runtime rollback CVars.
The default remains legacy (`0`) until per-instance state equivalence is automated.

```powershell
& 'D:\Developpement\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' `
  'D:\Developpement\MinecraftDeWish\MinecraftDeWish.uproject' `
  -game '/Game/FirstPerson/Lvl_FirstPersonTest' `
  -windowed -resx=1280 -resy=720 -NoSplash -NoSound -Unattended -NoPause `
  -stdout -log -ExecCmds="mdw.Sim.MigrateAll 1" `
  -SimReference=stationary-120-migrated-v2:120 -SimReferenceQuit
```

Counters at the end of the 120 s migrated run:

| Path | Expected scheduler steps | Legacy executions | Dispatched handlers |
| --- | ---: | ---: | ---: |
| Day/night | 1,191 | 0 | 1,191 |
| Player vitals | 476 | 0 | 476 |

All other paths stayed on their legacy authority. `deferred=0` and `dropped=0` for this run.

Frame statistics after a 5 s warm-up, same build and same CSV format:

| Run | p50 | p95 | p99 | Mean | Max |
| --- | ---: | ---: | ---: | ---: | ---: |
| Legacy v2 | 6.892 ms | 7.837 ms | 9.082 ms | 7.003 ms | 40.940 ms |
| Migrated v2 | 6.875 ms | 7.802 ms | 8.945 ms | 6.997 ms | 177.837 ms |

The migrated run has one isolated 177.8 ms frame at 69.9 s with no dropped simulation time. It is
not a scheduler backlog. It remains a separate hitch investigation.

This comparison proves dispatch routing and budget behavior. It does **not** yet prove that
day/night time and vitals regeneration reach the same authoritative state as the legacy path over
identical simulated time. That state-equivalence test is the gate before enabling migration by
default.

## Interpretation

- The fixed clock sustained 19.98 Hz on a stationary world with no accumulating backlog.
- The no-dropped-work counters (`coalesced=0`, `deferred=0`) show the six shadow probes fit easily
  inside the per-tick budget.
- The 95 s frame spike is not a simulation backlog: only 0.314 s total wall time was dropped over
  the full run. It remains a target for the next performance pass.
- Frame time includes rendering. This baseline does not isolate `UWorldSimulationSubsystem`
  Game Thread cost; Unreal Insights scopes remain available for that measurement.

## Next comparison

Re-run the same command and map after each cadence migration. A migration is accepted only when:

1. the relevant per-path expected/observed relationship is explained, not merely close;
2. authoritative day/night and vitals state matches the legacy path under the same simulated time;
3. no timer is removed until the rollback path and equivalence tests pass;
4. frame p95/p99 do not regress beyond the agreed budget.

A moving-player traversal scenario must be added before making claims about chunk streaming.
