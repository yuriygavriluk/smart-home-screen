---
title: Home consumption tile, ready for solar
source: user request in chat, 2026-12-26
references: []
---

## Intent & Invariants

Add a third tile to the main screen with the home's power use. The inverter has no solar panels (lifetime production 0.00 kWh), so solar stays hidden until the inverter records some.

- INV-1: Only the Deye tile shall use strong status colours.
- INV-2: The screen shall not show an energy value that is missing, invalid or stale as if it were current.
- INV-3: The firmware shall only read from Deye Cloud, with no extra requests for this tile.

Out of scope: battery and grid power flows, charts, monthly totals, controlling the inverter.
Must not change: the rules for green, red and grey; the temperature logic; the settings menu; the saved Wi-Fi.

## Requirements

- REQ-01: The main screen shall show a full-width tile below the Deye and Temperature tiles.
- REQ-02: WHILE inverter data is fresh, the tile shall show current home consumption and today's consumption.
- REQ-03: The tile shall show power below 1000 W in whole watts and from 1000 W in kilowatts with one decimal.
- REQ-04: The tile shall show today's energy with one decimal below 10 kWh and in whole kWh from 10 kWh.
- REQ-05: WHERE the inverter reports lifetime production or solar input above zero, the tile shall also show current solar power.
- REQ-06: IF inverter data is stale or was never received, THEN the tile shall show "--" for each value.
- REQ-07: IF one energy value is missing or not a number, THEN the tile shall show "--" for that value only, and the grid status shall still work.
- REQ-08: The clock, date, gear and both existing tiles shall stay complete and readable, with no overlap.

| Reported | Shown |
|---|---|
| 106 | 106 W |
| 999.6 | 1.0 kW |
| 1240 | 1.2 kW |
| "" or "12abc" | -- |
| 4.50 kWh | 4.5 kWh |
| 12.6 kWh | 13 kWh |

## Verification

- REQ-03, 04, 07: checks in the `screentest` build with fixed expected values, and a sample Deye reply through the real parser.
- REQ-01, 02, 05, 06, 08, INV-1, INV-2: captured images from the board of every sample state.
- Live: the real build shows the consumption Deye Cloud reports; the gear still opens the menu.
- INV-3: code review.
