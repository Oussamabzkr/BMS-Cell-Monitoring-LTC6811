# BMS System Architecture & Visual Data-Flow Diagrams

This document provides visual block diagrams and sequence charts for the STM32 Dual-MCU Battery Management System (BMS) Hardware-in-the-Loop (HIL) test environment.

---

## 1. Hardware System & Bus Topology

```mermaid
flowchart TB
    subgraph F407["STM32F407VET6 Master (BMS Core)"]
        direction TB
        M_CPU["ARM Cortex-M4F @ 168 MHz<br/>(APB1 Clock: 42 MHz)"]
        M_SPI["Bare-Metal SPI1 Driver<br/>(Mode 3: CPOL=1, CPHA=1)"]
        M_PEC["PEC15 Hardware/Software Engine<br/>(Polynomial: 0x4599)"]
        M_FSM["BMS Diagnostic State Machine<br/>(OV, UV, Open-Wire, Comm Loss)"]
        M_CAN["bxCAN1 Peripheral<br/>(500 kbps, ABOM Enabled)"]
        
        M_CPU --> M_SPI
        M_SPI --> M_PEC
        M_PEC --> M_FSM
        M_FSM --> M_CAN
    end

    subgraph F103["STM32F103C8T6 Gateway Node (AFE Sim & Bridge)"]
        direction TB
        G_CPU["ARM Cortex-M3 @ 72 MHz"]
        G_SPI["SPI1 Slave Engine<br/>(LTC6811 Command Decoder)"]
        G_SIM["Dynamic Cell Profile Lookup<br/>& Runtime Fault Injector"]
        G_CAN["bxCAN1 Peripheral<br/>(500 kbps)"]
        G_UART["USART1 SLCAN Bridge<br/>(115200 Baud UART)"]

        G_CPU --> G_SPI
        G_SPI --> G_SIM
        G_SIM --> G_CAN
        G_CAN <--> G_UART
    end

    subgraph PHYS_CAN["Physical CAN Bus Network"]
        T1["SN65HVD230 Transceiver 1<br/>(Master Node)"]
        T2["SN65HVD230 Transceiver 2<br/>(Gateway Node)"]
        BUS["Differential CAN Line<br/>(CANH / CANL + 120Ω Term.)"]
        
        T1 <===> BUS
        BUS <===> T2
    end

    subgraph HOST["Host Test & Validation Workstation"]
        TTY["USB-TTL UART Adapter<br/>(/dev/ttyUSB0)"]
        SLCAN["Linux SocketCAN Driver<br/>(slcand -> can0)"]
        PYTEST["pytest HIL Fault Suite<br/>& DBC Decoder (0x200-0x203)"]
        
        TTY <--> SLCAN
        SLCAN <--> PYTEST
    end

    %% Bus Connections
    M_SPI <== "SPI1 (PB3-PB5, PB7 CS)" ==> G_SPI
    M_CAN <-->|"PB8 (RX) / PB9 (TX)"| T1
    G_CAN <-->|"PA11 (RX) / PA12 (TX)"| T2
    G_UART <-->|"PA9 (TX) / PA10 (RX)"| TTY

    %% Styles
    classDef mcu fill:#1f2937,stroke:#3b82f6,stroke-width:2px,color:#fff;
    classDef bus fill:#1e293b,stroke:#f59e0b,stroke-width:2px,color:#fff;
    classDef host fill:#0f172a,stroke:#10b981,stroke-width:2px,color:#fff;
    class F407,F103 mcu;
    class PHYS_CAN bus;
    class HOST host;
```

---

## 2. LTC6811 SPI & PEC15 Protocol Exchange

```mermaid
sequenceDiagram
    autonumber
    participant M as STM32F407 Master
    participant S as STM32F103 AFE Simulator

    Note over M,S: Step 1: Wake-up & ADC Conversion Request
    M->>S: Pull CS LOW (PB7 -> PA4)
    M->>S: Send ADCV Command (0x02, 0x60) + PEC15 (0x07, 0x0E)
    S->>S: Trigger 12-Cell ADC Conversion Routine
    M->>S: Pull CS HIGH

    Note over M,S: Step 2: Read Cell Voltage Group A (Cells 1 - 3)
    M->>S: Pull CS LOW
    M->>S: Send RDCVA Command (0x00, 0x04) + PEC15 (0x07, 0xC2)
    S-->>M: Transmit 6 Bytes Data (V_C1, V_C2, V_C3) + 2 Bytes PEC15
    M->>M: Verify PEC15 Checksum
    M->>S: Pull CS HIGH

    Note over M,S: Step 3: Read Groups B, C, D (Cells 4 - 12)
    M->>S: Pull CS LOW
    M->>S: Send RDCVB / RDCVC / RDCVD + PEC15
    S-->>M: Transmit Data Payload + PEC15 Checksums
    M->>M: Compute OV/UV, Open-Wire & Passive Balancing Mask
    M->>S: Pull CS HIGH
```

---

## 3. BMS Diagnostic State Machine

```mermaid
stateDiagram-v2
    [*] --> INIT: Power On / Reset

    state INIT {
        [*] --> Clock_Setup
        Clock_Setup --> Reg_Init: Enable APB1/APB2 Clocks
        Reg_Init --> Self_Test: Configure SPI1 & bxCAN1
        Self_Test --> [*]: Loopback Pass
    }

    INIT --> NORMAL_ACQUISITION: Initialize 100 ms Trigger

    state NORMAL_ACQUISITION {
        [*] --> Read_SPI: Trigger LTC6811 ADCV
        Read_SPI --> Verify_PEC: Fetch 12 Cell Voltages
        Verify_PEC --> Evaluate_Limits: PEC15 Valid
    }

    NORMAL_ACQUISITION --> FAULT_DEBOUNCE: PEC Mismatch OR Open-Wire Detected
    NORMAL_ACQUISITION --> VOLTAGE_FAULT: Cell > 4.2V (OV) OR Cell < 2.8V (UV)
    NORMAL_ACQUISITION --> COMM_LOSS: SPI Response Timeout (> 3 Cycles)

    state FAULT_DEBOUNCE {
        [*] --> Increment_Counter
        Increment_Counter --> Filter_Window
        Filter_Window --> Latch_Fault: Fault Persists >= 3 Cycles
        Filter_Window --> NORMAL_ACQUISITION: Fault Cleared (Transient Spike)
    }

    state VOLTAGE_FAULT {
        [*] --> Assert_OV_UV_Bit
        Assert_OV_UV_Bit --> Disable_Balancing: Inhibit Discharge Trimming
    }

    state COMM_LOSS {
        [*] --> Assert_CommLoss_Bit
        Assert_CommLoss_Bit --> Emergency_Safety: Lock Pack Telemetry
    }

    FAULT_DEBOUNCE --> FAULT_BROADCAST: Fault Latched
    VOLTAGE_FAULT --> FAULT_BROADCAST
    COMM_LOSS --> FAULT_BROADCAST

    state FAULT_BROADCAST {
        [*] --> Pack_CAN_0x203: Update Fault Bitmask
        Pack_CAN_0x203 --> Transmit_CAN: Send Frame 0x203 over bxCAN1
    }

    FAULT_BROADCAST --> NORMAL_ACQUISITION: Reset Command / Clear Fault
```

---

## 4. HIL Automated Validation & Fault-Injection Pipeline

```mermaid
flowchart LR
    subgraph SCRIPT["Pytest Automation Suite"]
        TC1["test_normal_telemetry()"]
        TC2["test_pec15_fault_injection()"]
        TC3["test_open_wire_detection()"]
        TC4["test_over_under_voltage()"]
    end

    subgraph CAN_IF["SocketCAN Network (can0)"]
        INJ["Send Fault Command Frame<br/>(Inject Bad PEC / Open Wire)"]
        MON["Listen to CAN 0x200 - 0x203<br/>(DBC Signal Verification)"]
    end

    subgraph HW_BENCH["Physical Hardware Bench"]
        GATEWAY["STM32F103 Gateway Node"]
        MASTER["STM32F407 BMS Master"]
        
        GATEWAY <==>|"SPI1 Protocol"| MASTER
    end

    TC1 & TC2 & TC3 & TC4 --> INJ
    INJ -->|"SLCAN Bridge (UART)"| GATEWAY
    GATEWAY -->|"Inject Corrupted PEC / Data"| MASTER
    MASTER -->|"Broadcast Fault Status (0x203)"| GATEWAY
    GATEWAY -->|"SLCAN Bridge (UART)"| MON
    MON --> SCRIPT
```