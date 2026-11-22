# Traceability: requirement - test - result

Run: 2026-11-21T21:27:33, commit no-git, target: **HARDWARE /dev/ttyUSB0**

| Requirement | Text | Test(s) | Result |
|---|---|---|---|
| A-REQ-01 | Over-voltage (>= 4200 mV) and under-voltage (<= 3000 mV) detected after 3 cycles | baseline_no_fault, inject_overvoltage, inject_undervoltage_step9 | PASS |
| A-REQ-02 | Over-temperature (aux channel >= 4000 mV) detected after 3 cycles | inject_overtemperature | PASS |
| A-REQ-03 | Open wire (cell reading >= 6000 mV) detected after 3 cycles, not reported as over-voltage | inject_open_wire | PASS |
| A-REQ-04 | Communication loss (bad PEC or no answer) detected after 3 cycles | inject_bad_pec, inject_silence | PASS |
| A-REQ-05 | Passive balancing: cell above 3800 mV and more than 50 mV above the minimum | balancing_mask | PASS |
| A-REQ-06 | (text from your requirements table - no test yet) | - | **NOT COVERED** |
| A-REQ-07 | (text from your requirements table - no test yet) | - | **NOT COVERED** |
| A-CAN-01 | BMS_Status and cell frames carry the measured cell voltages (mV) | cell_voltages_match_profile | PASS |
| A-CAN-02 | BMS_Status published every 100 ms with an alive counter that increments modulo 16 | status_period_and_alive | PASS |
| A-CAN-03 | Faults are latched on CAN until a clear command is received | fault_latched_until_clear | PASS |
| A-GAP-STUCK | (gap documented by a test) | stuck_cell_observable_no_flag | PASS |

## Details

| Test | Pass | Detail |
|---|---|---|
| baseline_no_fault | yes | no fault bit with healthy AFE |
| cell_voltages_match_profile | yes | all 12 cells equal the simulator table |
| status_period_and_alive | yes | 29 frames, alive jumps 0, period min/avg/max = 98/101/104 ms (serial) |
| inject_overvoltage | yes | Fault_OV after 226 ms (includes serial latency) |
| inject_undervoltage_step9 | yes | Fault_UV after 312 ms (includes serial latency) |
| inject_overtemperature | yes | Fault_OT after 313 ms (includes serial latency) |
| inject_open_wire | yes | Fault_OpenWire after 313 ms (includes serial latency) |
| inject_bad_pec | yes | Fault_CommLoss after 313 ms (includes serial latency) |
| inject_silence | yes | Fault_CommLoss after 306 ms (includes serial latency) |
| balancing_mask | yes | mask 0xFF7, expected 0xFF7 |
| fault_latched_until_clear | yes | latched, cleared by 0x7F1 key 0xA5 |
| stuck_cell_observable_no_flag | yes | Cell04 3600->3600 mV while Cell01 3830->3650 mV; fault bit raised: False. No stuck-cell detection in the BMS yet (known gap). |
