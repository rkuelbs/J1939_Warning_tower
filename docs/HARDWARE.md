# Hardware release checks

Design reference is ESP32-EVB-IND, original ESP32-WROOM-32E, Rev L. Reviewed the
[Olimex schematic](https://github.com/OLIMEX/ESP32-EVB/blob/a3ec2f448109cb8f35ce7cb21a027bb7c837ab61/HARDWARE/REV-L/ESP32-EVB_Rev_L.pdf)
and [manual v1.0, August 2024](https://github.com/OLIMEX/ESP32-EVB/blob/a3ec2f448109cb8f35ce7cb21a027bb7c837ab61/DOCS/ESP32-EVB-user-manual.pdf).
Match the PCB revision and population before powering. Rev D and K2 schematics show
the same relay, IR and CAN GPIO labels. The manual describes a CH340T and micro
USB, while L shows CH340X. Transceiver substitutions are documented. Check actual
bridge, cable, transceiver, oscillator, contact order and jumper population on
each revision. No alternate board profiles have been qualified.

| Rev L circuit | Connection and behavior |
|---|---|
| CAN1 | 1 ground, 2 CANL, 3 CANH. GPIO35 input only, GPIO5 TX held high. SIT1050T shown. CAN_T1 open disconnects 120 Ω R47. |
| REL1, REL2 | GPIO32 and 33 drive NPN Q1/Q2 high to energize. Both connectors pin 1 NO, 2 common, 3 NC. Base pulldowns default off. |
| IR | GPIO12 drives Q7. Low is inactive, R56 pulls down. GPIO39 receiver unused. |
| Ethernet | LAN8710A, SMI 0, MDC 23, MDIO 18, external 50 MHz RMII input GPIO0. Fixed ESP32 TXD0/1 19/22, TX_EN 21, RXD0/1 25/26, CRS_DV 27. Board-powered PHY, PHY_RST1 open as drawn, no dedicated firmware power or reset GPIO. Driver uses software reset. |
| BUT1 | Active low on GPIO34, external pull-up. Assume stock button network. |

GPIO0 is also the boot strap. Preserve the oscillator gating and automatic programming
circuit. Avoid forcing GPIO0 low at reset for normal boot. Leave GPIO5 pulled high
and GPIO12 low through reset (flash voltage strap). Avoid external loads on strap
pins 0, 2, 5, 12 and 15. Do not fit the BUT1 boot modification for this design.
GPIO5 is detached from TWAI, with no TX queue. Firmware cannot guarantee the line
during ROM, reset or loss of power. Scope TXD and differential CAN for dominant
pulses through all power transitions before HPU connection. If this fails, isolate
TX electrically or use an independently verified silent transceiver before proceeding.

## Lamp circuit

**Hold point.** Access to [Banner TL70GRQ part 92335](https://www.bannerengineering.com/us/en/products/part.92335.html)
was denied. M12 pin numbers, common polarity, input current and segment mapping
remain unverified. Do not wire by generic cord colors. Obtain the exact five-pin
drawing, check plug versus mating face, trace each conductor unpowered and record
the common, green, red and unused pins. Confirm supply and sink/source requirements,
module order and steady-light switch settings. Insulate unused leads separately.

After verification, feed both relay commons from the appropriate protected control
rail. For sourcing inputs this is fused +12 V with lamp common at ground. For
sinking inputs switch ground with common at protected +12 V only if explicitly
supported. Follow the manufacturer diagram for any separate supply. Use CON1 NO
to green and CON2 NC to red. Never apply lamp voltage to GPIO. Verify contact
continuity before use. Coil LEDs show energization, independent of lamp color.

| Command | GPIO32 | GPIO33 | Green | Red |
|---|---:|---:|---|---|
| Normal | 1 | 1 | on | off |
| Alarm, uncommissioned, startup or red test | 0 | 0 | off | on |
| Flash caution, dark half | 0 | 1 | off | off |
| Reset or loss of 5 V with 12 V present and coils released | low/off | low/off | off | on |

Flashing alternates two seconds on and two off. Solid is default to reduce wear.
Contacts may bounce or overlap. No feedback detects a stuck contact or failed lamp.
Loss of 12 V extinguishes both lamps. This is supplemental indication only, without
a safety rating. Retain independent engine protection.

## Supply

Keep the AHD16-9-1939S disconnected until the actual HPU drawing, keying and
measurements confirm A ground, B battery positive, C high, D low and E shield if
fitted. Check shield bonding with the OEM. The board shares signal and supply
ground. Assess ground offsets and isolation before connection. Route verified B
through a fuse near entry and suitable reverse polarity and transient protection
to the nominal 12 V block. Feed the lamp and a rated 12-to-5 V converter separately.
Distribute regulated 5 V to the board using the verified input polarity. Size the
protection and conductors for measured inrush, load, fault current and temperature.
Check cranking dips against the lamp's 12–30 V range. Never assume the diagnostic
port can supply this assembly. Do not add termination on an existing terminated bus.
