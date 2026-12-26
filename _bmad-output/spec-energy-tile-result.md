---
title: "Home consumption tile, ready for solar"
ticket: ""
source: "_bmad-output/spec-energy-tile.md"
status: built
interactive: true
review: "medium"
baseline_revision: "61a7e14e02f15bf49dcdae5f5e25a8ec405dcfdb"
---

## Verification & AC Proof

Commands: `pio run -e panel4`, `pio run -e screentest`, then `tools/ui_test.py OUT reset log:9 dump:live samples tap:442,28 dump:settings` on the board. 16 of 16 CHECK lines passed.

| ID | Implementation | Executed test | Observed result |
|---|---|---|---|
| REQ-01 | `src/home.h:188` | capture `live` | Full-width tile below the two others |
| REQ-02 | `src/home.h:188` | capture `live`; final build log | 101 W and 4.5 kWh, equal to the Deye Cloud reply |
| REQ-03 | `src/home.h:161` | CHECK watts, zero, below 1 kW, rounds to 1 kW, kilowatts | ok |
| REQ-04 | `src/home.h:166` | CHECK energy, below 10 kWh, rounds to 10 kWh, large energy | ok |
| REQ-05 | `src/home.h:188` | captures `solar`, `live` | Solar shown with production, hidden without. Real panels: NOT VERIFIED |
| REQ-06 | `src/home.h:112` | captures `stale`, `errors` | "--" for each value; the solar column is hidden |
| REQ-07 | `src/main.cpp:165` | CHECK empty, broken, nan, grid still works, other value kept; capture `partial` | ok |
| REQ-08 | `src/home.h:172` | CHECK home fits, solar fits; all captures | No overlap with 10.0 kW, 10.0 kW and 105 kWh |
| INV-1 | `src/home.h:188` | all captures | Only the Deye tile is green or red |
| INV-2 | `src/home.h:112` | captures `stale`, `errors`, `partial` | No old or invalid value shown |
| INV-3 | `src/main.cpp:171` | code review | Same request as before, read only |

## Review

Level: medium, one independent reviewer. Verdict: changes needed, one finding.

- Fixed: the solar value overlapped "Used today" at ordinary values. Units are now smaller, and two CHECK lines guard the fit.
- Coverage gap: the solar field names (`totalDcInputPower`, `cumulativeProductionActive`) cannot be proved without panels.
