# Hardware Test Bench Layout & Pin Mapping Diagrams

This document provides visual wiring diagrams and flowchart procedures for setting up and verifying the dual-MCU BMS hardware test bench.

---

## 1. Physical Bench Connectivity Layout

```mermaid
flowchart LR
    subgraph ST1["ST-Link V2 #1"]
        SWD1["SWDIO / SWCLK / GND"]
    end

    subgraph ST2["ST-Link V2 #2"]
        SWD2["SWDIO / SWCLK / GND"]
    end

    subgraph M_BOARD["STM32F407VET6 Devebox (BMS Master)"]
        direction TB
        M_SPI_PINS["SPI1 Pins:<br/>PB3 (SCK)<br/>PB4 (MISO)<br/>PB5 (MOSI)<br/>PB7 (CS)"]
        M_CAN_PINS["CAN1 Pins:<br/>PB8 (RX)<br/>PB9 (TX)"]
        M_PWR["Power: 3.3V / GND"]
    end

    subgraph G_BOARD["STM32F103C8T6 Blue Pill (AFE Sim & Gateway)"]
        direction TB
        G_SPI_PINS["SPI1 Pins:<br/>PA5 (SCK)<br/>PA6 (MISO)<br/>PA7 (MOSI)<br/>PA4 (NSS)"]
        G_CAN_PINS["CAN1 Pins:<br/>PA11 (RX)<br/>PA12 (TX)"]
        G_UART_PINS["USART1 Pins:<br/>PA9 (TX)<br/>PA10 (RX)"]
        G_PWR["Power: 3.3V / GND"]
    end

    subgraph TRANS1["Transceiver #1 (SN65HVD230)"]
        T1_IN["TXD / RXD"]
        T1_OUT["CANH / CANL"]
        T1_RS["RS Pin -> GND"]
    end

    subgraph TRANS2["Transceiver #2 (SN65HVD230)"]
        T2_IN["TXD / RXD"]
        T2_OUT["CANH / CANL"]
        T2_RS["RS Pin -> GND"]
    end

    subgraph PC_LINK["PC Interface"]
        TTL["USB-TTL UART Adapter<br/>(PA9/PA10 -> PC)"]
    end

    %% SWD Debug
    SWD1 <==> M_BOARD
    SWD2 <==> G_BOARD

    %% SPI Direct Connect
    M_SPI_PINS <===>|"Direct Short Jumper Wires (<= 15cm)"| G_SPI_PINS

    %% CAN Node 1
    M_CAN_PINS <---> T1_IN
    
    %% CAN Node 2
    G_CAN_PINS <---> T2_IN

    %% Physical CAN Bus
    T1_OUT <===>|"Differential Bus Wire (120Ω Terminated)"| T2_OUT

    %% PC UART Link
    G_UART_PINS <---> TTL
```

---

## 2. Comprehensive Pin Mapping Architecture

```mermaid
flowchart TD
    subgraph MASTER_PINOUT["STM32F407VET6 Master Pin Assignment"]
        direction LR
        PB3["PB3: SPI1_SCK (AF5)"]
        PB4["PB4: SPI1_MISO (AF5)"]
        PB5["PB5: SPI1_MOSI (AF5)"]
        PB7["PB7: SPI1_CS (GPIO Out)"]
        PB8["PB8: CAN1_RX (AF9)"]
        PB9["PB9: CAN1_TX (AF9)"]
        PA2["PA2: USART2_TX (Debug text)"]
    end

    subgraph GATEWAY_PINOUT["STM32F103C8T6 Gateway Pin Assignment"]
        direction LR
        PA5["PA5: SPI1_SCK (Input)"]
        PA6["PA6: SPI1_MISO (Alt Out)"]
        PA7["PA7: SPI1_MOSI (Input)"]
        PA4["PA4: SPI1_NSS (Input)"]
        PA11["PA11: CAN1_RX"]
        PA12["PA12: CAN1_TX"]
        PA9["PA9: USART1_TX (SLCAN)"]
    end

    PB3 === PA5
    PB4 === PA6
    PB5 === PA7
    PB7 === PA4
    PB8 <===> PA11
    PB9 <===> PA12

    classDef master fill:#1e3a8a,stroke:#60a5fa,color:#fff;
    classDef gateway fill:#14532d,stroke:#4ade80,color:#fff;
    class MASTER_PINOUT master;
    class GATEWAY_PINOUT gateway;
```

---

## 3. Pre-Power Electrical Verification Checklist

```mermaid
flowchart TD
    START([Begin Electrical Pre-Check]) --> Q1{Measure Ground Resistance<br/>Between F407, F103 & Transceivers}
    
    Q1 -- "R > 0.5 Ω" --> FIX_GND[Fix Common Ground Wire Harness] --> Q1
    Q1 -- "R < 0.5 Ω (Pass)" --> Q2{Measure CAN Bus Resistance<br/>Between CANH & CANL}
    
    Q2 -- "R = 120 Ω (Single Term)" --> FIX_TERM[Add 120 Ω Resistor to Second Node] --> Q2
    Q2 -- "R = 0 Ω / High Z" --> FIX_CAN_WIRE[Fix Short / Open CAN Cable] --> Q2
    Q2 -- "R ≈ 60 Ω (Pass)" --> Q3{Measure RS Pin Voltage<br/>On SN65HVD230 Modules}

    Q3 -- "V > 0 V (Floating/High)" --> FIX_RS[Connect RS Pin directly to GND] --> Q3
    Q3 -- "V = 0 V (Pass)" --> Q4{Check JTAG / SWD Settings<br/>In STM32CubeIDE}

    Q4 -- "JTAG Selected" --> FIX_SWD[Switch Debug Interface to SWD Mode] --> Q4
    Q4 -- "SWD Selected (Pass)" --> READY([Bench Safe to Power On & Flash])

    classDef check fill:#1e293b,stroke:#f59e0b,color:#fff;
    classDef pass fill:#064e3b,stroke:#34d399,color:#fff;
    classDef fix fill:#7f1d1d,stroke:#f87171,color:#fff;
    class Q1,Q2,Q3,Q4 check;
    class READY pass;
    class FIX_GND,FIX_TERM,FIX_CAN_WIRE,FIX_RS,FIX_SWD fix;
```