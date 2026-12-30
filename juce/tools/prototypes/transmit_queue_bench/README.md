# Transmit queue bench

<!-- TASK-VST-003, RQ-VST-024, ADR-VST-001 (DEC-VST-007) -->

Evidence of `agnos-process/1.requirements/KB-VST-transmit-queue-report.md`. Prototype code, not built by the project.

- `Bench.cpp [seconds]`: backlog, age of the values and delay of a matrix command under automation.
- `Fuzz.cpp <mode> <automation> <first seed> <runs>`: random matrix edits, compared with a simulated Xpander. Mode 0: queue of today; 1: first proposal, rejected; 2: queue with table, not kept.
- `Sweep.cpp <mode> <delay> <other curves: 0 or 1>`: values sent for a cutoff automated from 20 to 60 in one second.
- `Gap.cpp <delay> <seconds>`: longest time without a new value.

To run it: copy `juce/` out of the repository; in the copies of `AbstractController.hpp` and `XpanderController.hpp`, make the private and protected parts public; add these files as programs linked with `xpl_controller`, `xpl_settings` and `winmm`; build with `XPL_BUILD_APP=OFF`. Windows only.
