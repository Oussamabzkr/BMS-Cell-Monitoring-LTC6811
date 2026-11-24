# Project A: BMS Cell Monitoring (LTC6811 Protocol) — Requirements Specification

**Target Platform:** STM32F407VET6 (BMS Master) & STM32F103C8T6 Blue Pill (AFE Simulator)  
**Target Evidence Level:** Target-validated against an on-target AFE simulator  
**Repository Path:** `powertrain-lab/bms-afe/docs/requirements.md`

---

## 1. Functional & Communication Requirements

| Req ID | Category | Requirement Description | Verification Method | Target Step |
| :--- | :--- | :--- | :--- | :--- |
| **A-REQ-01** | **SPI Physical Layer** | The BMS master (`STM32F407`) shall communicate with the AFE simulator (`STM32F103`) via register-level SPI1 (`PB3` SCK, `PB4` MISO, `PB5` MOSI, `PA4` CS) configured in **SPI Mode 3** ($\text{CPOL}=1, \text{CPHA}=1$) at $250\text{ kHz}$ and $1\text{ MHz}$. | Logic analyzer capture (decoded SPI frames) & loopback echo test | A2 |
| **A-REQ-02** | **Data Integrity (PEC15)** | Both master and simulator shall compute and append a 15-bit Packet Error Code ($\text{PEC15}$) to all command and data frames. Any received frame with an invalid $\text{PEC15}$ shall be rejected and flagged without updating cell states. | Host unit tests (`gcc` / `make test`) using datasheet test vectors & injected bit flips | A3 |
| **A-REQ-03** | **Cell & Temp Acquisition** | Every $100\text{ ms}$, the BMS master shall wake the AFE, trigger ADC conversions (`ADCV`), read cell voltage groups A through D ($12$ cells), read auxiliary temperature register groups, and convert raw counts to $\text{mV}$ and $^{\circ}\text{C}$. | Target execution log & logic analyzer frame sequence verification | A4, A7 |
| **A-REQ-04** | **Voltage & Temp Thresholds** | The BMS application shall monitor all $12$ cell voltages and pack temperatures against configurable over-voltage (OV), under-voltage (UV), and over-temperature (OT) limits with software debounce filtering before latching a fault state. | Simulink discharge profile streaming & automated fault-injection (`pytest`) | A6, A7, A9 |
| **A-REQ-05** | **Communication Loss** | If the BMS master fails to receive valid $\text{PEC15}$-verified responses from the AFE for **$3$ consecutive read cycles** ($300\text{ ms}$), it shall assert a `COMM_LOSS` fault flag. | Runtime fault injection (`silence` mode on Blue Pill AFE simulator) | A5, A7, A9 |
| **A-REQ-06** | **Open-Wire & Stuck-Cell** | The BMS master shall execute diagnostic checks to detect open-wire conditions on sense lines and stuck-cell voltage anomalies, asserting dedicated fault bits upon detection. | Runtime fault injection (`open_wire` and `stuck_cell` modes on AFE simulator) | A5, A7, A9 |
| **A-REQ-07** | **Passive Cell Balancing** | When cell voltage spread ($\Delta V = V_{\max} - V_{\min}$) exceeds a defined threshold during non-faulted operation, the BMS master shall compute balancing decisions and write configuration registers (`WRCFG`) to enable discharge switches for high cells. | Target log inspection & `RDCFG` read-back verification | A4, A7 |
| **A-REQ-08** | **CAN Telemetry Reporting** | The BMS master shall transmit periodic CAN frames at $500\text{ kbit/s}$ (defined in `dbc/bms.dbc`) containing individual cell voltages, $V_{\min}/V_{\max}$, active fault bitfields, and a modulo-16 alive counter. | PC capture via `slcan` gateway, `python-can`, and `cantools` DBC decoding | A8, A9 |

---

## 2. Non-Functional & Timing Requirements

| Req ID | Category | Requirement Description | Acceptance Criteria | Target Step |
| :--- | :--- | :--- | :--- | :--- |
| **A-REQ-09** | **Read Cycle Timing Budget** | The complete SPI acquisition and processing cycle (wake-up, `ADCV`, register readback, $\text{PEC15}$ verification, and fault evaluation) shall execute well within the $100\text{ ms}$ task period. | Measured via DWT cycle counter on `STM32F407` and GPIO toggle on logic analyzer ($t_{\text{cycle}} \ll 100\text{ ms}$) | A10 |
| **A-REQ-10** | **Host Portability** | Core protocol algorithms ($\text{PEC15}$ calculation, raw-to-$\text{mV}$ conversion, threshold debounce, and balancing logic) shall be written in hardware-independent C and pass automated unit tests on the host PC (`WSL` / `gcc`). | `make test` passes $100\%$ in CI (GitHub Actions) without HAL dependencies | A3, S3 |
| **A-REQ-11** | **Automated Verification** | All fault modes (`bad_pec`, `stuck_cell`, `open_wire`, `silence`, threshold breach) shall be reproducible via automated `pytest` scripts sending CAN control frames through the `slcan` gateway and verifying the resulting CAN fault bits. | Automated `pytest` HTML/text report and completed traceability matrix | A9 |

---

## 3. Traceability Matrix Template (Complete in Step A9 / A11)

| Req ID | Source File / Function | Test Case ID | Evidence Artifact | Status |
| :--- | :--- | :--- | :--- | :--- |
| **A-REQ-01** | `firmware/src/spi1_ll.c` | `TC-A01` | `docs/evidence/spi_mode3_capture.png` | Planned |
| **A-REQ-02** | `libs/crc_pec15/pec15.c` | `TC-A02` | `docs/evidence/pec15_unit_test.log` | Planned |
| **A-REQ-03** | `firmware/src/ltc6811.c` | `TC-A03` | `docs/evidence/cell_read_log.txt` | Planned |
| **A-REQ-04** | `firmware/src/bms_app.c` | `TC-A04` | `docs/evidence/pytest_report.html` | Planned |
| **A-REQ-05** | `firmware/src/bms_app.c` | `TC-A05` | `docs/evidence/pytest_report.html` | Planned |
| **A-REQ-06** | `firmware/src/bms_app.c` | `TC-A06` | `docs/evidence/pytest_report.html` | Planned |
| **A-REQ-07** | `firmware/src/bms_app.c` | `TC-A07` | `docs/evidence/balancing_log.txt` | Planned |
| **A-REQ-08** | `firmware/src/bms_can.c` | `TC-A08` | `docs/evidence/cantools_decode.txt` | Planned |
| **A-REQ-09** | `firmware/src/main.c` | `TC-A09` | `docs/evidence/timing_budget.md` | Planned |
| **A-REQ-10** | `libs/crc_pec15/`, `testbench/` | `TC-A10` | GitHub Actions CI run | Planned |
| **A-REQ-11** | `testbench/test_bms_faults.py` | `TC-A11` | `docs/evidence/pytest_report.html` | Planned |