# STM32 BMS Cell Monitoring & LTC6811 HIL Test Bench

![Host Unit Tests](https://github.com/oussamabouzakoura/stm32-bms-ltc6811-hil/actions/workflows/ci.yml/badge.svg)
[![Target MCU](https://img.shields.io/badge/Master-STM32F407VET6-blue)](#hardware-architecture)
[![HIL Node](https://img.shields.io/badge/AFE_Sim_%26_Gateway-STM32F103C8T6-blue)](#hardware-architecture)
[![CAN Bus](https://img.shields.io/badge/CAN_2.0B-500_kbit%2Fs-orange)](#can-bus-protocol--dbc)
[![Compliance](https://img.shields.io/badge/Standards-ISO_26262_Principles-green)](#bms-diagnostic-state-machine)

A bare-metal **Battery Management System (BMS) Cell Monitoring firmware** built for **STM32F407**, implementing the **LTC6811** SPI protocol with 15-bit **PEC CRC** verification and **500 kbit/s CAN** telemetry. The architecture is validated in a dual-MCU Hardware-in-the-Loop (HIL) environment against an **STM32F103 AFE Simulator & SLCAN Gateway** backed by an automated **Python/`pytest` fault-injection suite**.

---

## 1. System Scope & Engineering Boundaries

To adhere to industry transparency standards, the implementation scope is categorized as follows:

* **Target-Validated Hardware Execution:**
  * Register-level bare-metal `SPI1` (Mode 3, 262.5 kHz – 1.05 MHz) driver on STM32F407.
  * Hardware 15-bit Packet Error Code (PEC15) CRC calculation and verification engine.
  * BMS Protection State Machine: Over-Voltage (OV), Under-Voltage (UV), open-wire detection with debounce window, 3-cycle comm-loss latching, and passive cell balancing decision logic.
  * Register-level `bxCAN1` driver running at 500 kbit/s with Automatic Bus-Off Management (ABOM).
  * Sub-microsecond deterministic loop profiling via the ARM Cortex-M4 DWT Cycle Counter.
* **HIL Emulation & Simulation:**
  * **AFE & Cell Emulation:** The LTC6811 AFE IC and 12-cell lithium-ion pack voltages are dynamically simulated on an STM32F103C8T6 target (`afe_sim/`). High-voltage battery packs and physical isoSPI transformer interfaces are excluded.
  * **CAN Bridge:** The STM32F103 target acts dual-role as an SLCAN (LAWICEL CAN-to-UART) gateway, exposing physical CAN frames directly to Linux SocketCAN (`can0`).

---

## 2. Hardware Architecture & Interconnection

```text
+---------------------------------------------------------------------------------------+
|                                HARDWARE LAB BENCH LAYOUT                              |
+---------------------------------------------------------------------------------------+
|                                                                                       |
|   +--------------------------+                         +--------------------------+   |
|   |   STM32F407VET6 MASTER   |                         |  STM32F103C8T6 GATEWAY   |   |
|   |                          |                         |                          |   |
|   |  - Core: Cortex-M4F      |    SPI1 (Mode 3)       |  - AFE Simulator Engine  |   |
|   |  - Clock: 168 MHz        |  - SCK  : PB3 (AF5)    |  - SLCAN UART Bridge     |   |
|   |  - APB1 : 42 MHz         |  - MISO : PB4 (AF5)    |  - SPI Slave (Mode 3)    |   |
|   |                          |  - MOSI : PB5 (AF5)    |                          |   |
|   |  - SPI Driver (Reg-level)|  - CS   : PB7 (GPIO)   |  - Pinout: PA5(SCK),     |   |
|   |  - PEC15 CRC Engine      | <---------------------> |    PA6(MISO), PA7(MOSI), |   |
|   |  - BMS State Machine     |                         |    PA4(CS)               |   |
|   +------------+-------------+                         +------------+-------------+   |
|                |                                                    |                 |
|                | PB8 (RX) / PB9 (TX)                                | PA11 (RX) / PA12 (TX)
|                v                                                    v                 |
|   +--------------------------+                         +--------------------------+   |
|   |  SN65HVD230 Transceiver  |                         |  SN65HVD230 Transceiver  |   |
|   +------------+-------------+                         +------------+-------------+   |
|                |                                                    |                 |
|                +============ Differential CAN Bus (500 kbps) ========+                 |
|                              - CANH / CANL Differential Pair                          |
|                              - 120 Ohm Termination Resistors                          |
|                                                                     |                 |
|                                                                     v                 |
|                                                        +--------------------------+   |
|                                                        | UART Link (115200 Baud)  |   |
|                                                        | PA9 (TX) / PA10 (RX)     |   |
|                                                        +------------+-------------+   |
|                                                                     |                 |
+---------------------------------------------------------------------|-----------------+
                                                                      v
                                                        +--------------------------+
                                                        | Linux / WSL Host Bench   |
                                                        |  - SocketCAN (can0)      |
                                                        |  - pytest Fault Suite    |
                                                        +--------------------------+
```

### Complete Pinout Mapping

| Signal | STM32F407 (Master) | STM32F103 (AFE Sim / Gateway) | Description / Notes |
| :--- | :--- | :--- | :--- |
| **SPI1 SCK** | `PB3` (AF5) | `PA5` | SPI Mode 3 (`CPOL=1, CPHA=1`), JTAG disabled to free `PB3` |
| **SPI1 MISO** | `PB4` (AF5) | `PA6` | Data in from AFE slave + 15-bit PEC CRC |
| **SPI1 MOSI** | `PB5` (AF5) | `PA7` | LTC6811 command output from Master |
| **SPI1 CS** | `PB7` (Output) | `PA4` (NSS) | Software Chip Select (Active Low) |
| **CAN1 RX** | `PB8` (AF9) | `PA11` | CAN Controller Receive Line |
| **CAN1 TX** | `PB9` (AF9) | `PA12` | CAN Controller Transmit Line |
| **SLCAN UART**| — | `PA9` (TX) / `PA10` (RX) | 115200 baud UART bridge to PC USB-TTL adapter |
| **GND** | `GND` | `GND` | **Mandatory Common Ground Reference** |

---

## 3. CAN Bus Protocol & DBC Reference (`dbc/bms.dbc`)

Telemetry frames are packed according to `dbc/bms.dbc` and broadcast every **100 ms** over the physical 500 kbit/s bus:

| CAN ID | Frame Name | DLC | Signals & Bit Layout |
| :--- | :--- | :--- | :--- |
| **`0x200`** | `BMS_CELL_VOLT_1_4` | 8 | `Cell_01_mV` .. `Cell_04_mV` (`uint16`, 1 mV/bit, 0–5000 mV) |
| **`0x201`** | `BMS_CELL_VOLT_5_8` | 8 | `Cell_05_mV` .. `Cell_08_mV` (`uint16`, 1 mV/bit, 0–5000 mV) |
| **`0x202`** | `BMS_CELL_VOLT_9_12` | 8 | `Cell_09_mV` .. `Cell_12_mV` (`uint16`, 1 mV/bit, 0–5000 mV) |
| **`0x203`** | `BMS_PACK_STATUS` | 8 | `Pack_SOC` (`uint16`, 0.1%/bit), `Fault_Flags` (`uint16`), `Balance_Mask` (`uint32`) |

### Fault Flags Mask Breakdown (`0x203`)

| Bit Position | Fault Name | Trigger Condition |
| :--- | :--- | :--- |
| `Bit 0` | `OV_FAULT` | Any cell voltage > 4200 mV |
| `Bit 1` | `UV_FAULT` | Any cell voltage < 2800 mV |
| `Bit 2` | `PEC_FAULT` | SPI PEC15 checksum mismatch |
| `Bit 3` | `OPEN_WIRE` | Cell sensing wire open circuit detected |
| `Bit 4` | `COMM_LOSS` | SPI communication timeout (> 3 consecutive cycles) |

---

## 4. Verification & Validation Framework

### Step A9: Automated HIL Fault Injection (`tests/`, `tools/`)
The test bench automates fault verification via physical CAN frames using Linux SocketCAN:
* `tests/fi_core.py`: Python engine for commanding fault states on the AFE simulator and monitoring frame `0x203`.
* `tests/test_fault_injection.py`: `pytest` suite enforcing pass/fail criteria on PEC corruptions, open-wire conditions, cell voltage threshold breaches, and comm-loss timeouts.
* `tools/check_dbc.py` & `tools/check_evidence.py`: Automated sanity checks enforcing strict alignment between C frame structures (`bms_can_pack.c`) and `dbc/bms.dbc`.

### Step A10: Deterministic Execution Profiling (`timing_dwt.c`)
To guarantee execution within the **100 ms** cyclic budget, the BMS Master uses the ARM Cortex-M4 DWT (Data Watchpoint and Trace) cycle counter to profile real-time execution:

$$\text{Execution Time (ms)} = \frac{\text{DWT Cycles}}{\text{168,000,000 Hz}} \times 1000$$

* **12-Cell SPI Acquisition & PEC Check:** Measured via DWT cycles (logged in `docs/measurements_A10.md`).
* **Debounce & Balancing Processing:** Evaluated every 100 ms.
* **CAN Frame Packing & Transmission Queue:** $< 5\text{ }\mu\text{s}$ per frame.

### Step A11: Continuous Integration & Host Testing
Every push to the repository automatically triggers the GitHub Actions CI workflow (`.github/workflows/ci.yml`), which compiles and runs native host C unit tests using `gcc` and `make test`:
* **`tests/test_can.c`**: Validates DBC packing/unpacking and bit-shifting logic.
* **`tests/test_a9_a10.c`**: Validates PEC15 test vectors against datasheet specifications.
* **`Core/Src/pec15.c`**: Validates host-side CRC lookup table integrity.

---

## 5. Quick Start Guide

### 1. Execute Host C Unit Tests (Local / WSL)
```bash
make clean && make test
python3 tools/check_dbc.py
```

### 2. Connect the SLCAN Gateway (WSL SocketCAN)
```bash
# Attach serial port at 500 kbps (s6)
sudo slcand -o -c -s6 -S 115200 /dev/ttyUSB0 can0
sudo ip link set can0 up txqueuelen 1000

# Monitor raw bus traffic
candump -tz can0
```

### 3. Run Automated HIL Fault-Injection Suite
```bash
pytest -v tests/test_fault_injection.py | tee evidence/pytest_report.txt
python3 tools/check_evidence.py
```

---

## 6. Repository Layout

```text
├── .github/
│   └── workflows/
│       └── ci.yml               # Automated CI workflow running host unit tests
├── bms_master/                  # STM32F407VET6 CubeIDE project (BMS Master node)
│   └── Core/
│       ├── Inc/                 # Drivers (SPI, CAN, LTC6811, PEC15, DWT, Application)
│       └── Src/                 # Bare-metal register-level implementation
├── afe_sim/                     # STM32F103C8T6 CubeIDE project (AFE Simulator + Gateway)
│   └── Core/
│       ├── Inc/                 # SPI Slave, AFE Lookup Tables, SLCAN Bridge
│       └── Src/                 # Emulation engine & UART protocol translator
├── dbc/                         # Network matrix definition (bms.dbc)
├── docs/                        # Architecture specs, data flow, and timing measurement logs
├── evidence/                    # Test reports, hardware setup guides, and verification logs
├── tests/                       # C host unit tests and Python pytest fault injection scripts
├── tools/                       # Evidence validation and DBC consistency checking scripts
└── Makefile                     # Host-side C build and unit test runner
```# BMS-Cell-Monitoring-LTC6811
