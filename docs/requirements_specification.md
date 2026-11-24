# BMS Cell Monitoring (LTC6811 Protocol) — Requirements Specification

**Target Platform:** STM32F407VET6 (BMS Master) & STM32F103C8T6 Blue Pill (AFE Simulator)  
**Target Evidence Level:** Target-validated against an on-target AFE simulator  

---

## 1. Functional & Communication Requirements

| Req ID | Category | Requirement Description | Verification Method |
| :--- | :--- | :--- | :--- |
| **REQ-01** | **SPI Physical Layer** | The BMS master (`STM32F407`) shall communicate with the AFE simulator (`STM32F103`) via register-level SPI1 (`PB3` SCK, `PB4` MISO, `PB5` MOSI, `PA4` CS) configured in **SPI Mode 3** ($\text{CPOL}=1, \text{CPHA}=1$) at $250\text{ kHz}$ and $1\text{ MHz}$. | Logic analyzer capture (decoded SPI frames) & loopback echo test |
| **REQ-02** | **Data Integrity (PEC15)** | Both master and simulator shall compute and append a 15-bit Packet Error Code ($\text{PEC15}$) to all command and data frames. Any received frame with an invalid $\text{PEC15}$ shall be rejected and flagged without updating cell states. | Host unit tests (`gcc` / `make test`) using datasheet test vectors & injected bit flips |
| **REQ-03** | **Cell & Temp Acquisition** | Every $100\text{ ms}$, the BMS master shall wake the AFE, trigger ADC conversions (`ADCV`), read cell voltage groups A through D ($12$ cells), read auxiliary temperature register groups, and convert raw counts to $\text{mV}$ and $^{\circ}\text{C}$. | Target execution log & logic analyzer frame sequence verification |
| **REQ-04** | **Voltage & Temp Thresholds** | The BMS application shall monitor all $12$ cell voltages and pack temperatures against configurable over-voltage (OV), under-voltage (UV), and over-temperature (OT) limits with software debounce filtering before latching a fault state. | Simulink discharge profile streaming & automated fault-injection (`pytest`) |
| **REQ-05** | **Communication Loss** | If the BMS master fails to receive valid $\text{PEC15}$-verified responses from the AFE for **$3$ consecutive read cycles** ($300\text{ ms}$), it shall assert a `COMM_LOSS` fault flag. | Runtime fault injection (`silence` mode on Blue Pill AFE simulator) |
| **REQ-06** | **Open-Wire & Stuck-Cell** | The BMS master shall execute diagnostic checks to detect open-wire conditions on sense lines and stuck-cell voltage anomalies, asserting dedicated fault bits upon detection. | Runtime fault injection (`open_wire` and `stuck_cell` modes on AFE simulator) |
| **REQ-07** | **Passive Cell Balancing** | When cell voltage spread ($\Delta V = V_{\max} - V_{\min}$) exceeds a defined threshold during non-faulted operation, the BMS master shall compute balancing decisions and write configuration registers (`WRCFG`) to enable discharge switches for high cells. | Target log inspection & `RDCFG` read-back verification |
| **REQ-08** | **CAN Telemetry Reporting** | The BMS master shall transmit periodic CAN frames at $500\text{ kbit/s}$ (defined in `dbc/bms.dbc`) containing individual cell voltages, $V_{\min}/V_{\max}$, active fault bitfields, and a modulo-16 alive counter. | PC capture via `slcan` gateway, `python-can`, and `cantools` DBC decoding |

---
