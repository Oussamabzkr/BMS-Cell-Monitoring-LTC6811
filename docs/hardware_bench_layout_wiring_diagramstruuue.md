# Physical Bench Connectivity Layout

This document provides visual wiring diagrams and flowchart procedures for setting up and verifying the dual-MCU BMS hardware test bench.

---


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
