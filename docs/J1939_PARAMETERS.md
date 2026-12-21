# Passive J1939 decoding

[Parameter registry](../main/parameters.hpp) is the authoritative implementation
table. Cross-checked each row against the matching SPN in
[TruckDevil spn_list](https://github.com/LittleBlondeDevil/TruckDevil/blob/0bef98bb9513f85863437c2408b05ea20943dd9d/truckdevil/resources/json_files/spn_list.json)
and its [PGN list](https://github.com/LittleBlondeDevil/TruckDevil/blob/0bef98bb9513f85863437c2408b05ea20943dd9d/truckdevil/resources/json_files/pgn_list.json).
These are secondary references. Confirm against the current SAE J1939DA and
engine documentation before relying on additional signals. SPN 190 also follows
the supplied EEC1 specification. No engine capture has been verified.

| PGN | SPNs in registry order for this PGN | Nominal update |
|---|---|---|
|61444|190 RPM, 513 torque|variable|
|65262|110 coolant, 175 oil temperature, 174 fuel temperature|1 s|
|65263|100 oil pressure, 111 coolant level|500 ms|
|61443|92 load|50 ms preferred|
|65271|168 battery|1 s|
|65270|105 intake temperature, 102 intake pressure|500 ms|
|65266|183 fuel rate|100 ms|
|65253|247 hours|variable|
|65276|96 fuel level|1 s|
|65110|1761 DEF level|1 s|

The registry gives zero-based byte position and width (multiply by eight for
bits), scale, offset, canonical unit and timeout in ms. Each signal uses its configured
timeout. Registry values seed the factory defaults. Rates can differ by ECU. Decode unsigned little endian, multiply by
scale and add offset. Most significant byte 00–FA is data, FB–FD reserved
(including parameter-specific indications treated as unusable), FE error and
FF unavailable. For example 40 38 yields 14400 counts or 1800 RPM. Zero counts
is valid. Require eight-byte extended data frames. PDU1 clears PS in the PGN
and uses it as destination. PDU2 retains PS. Priority is independent.
Discovery includes other ECUs but only the selected source updates readings.
Display conversion uses °F = 1.8 × °C + 32, psi = kPa / 6.894757 and
US gal/h = L/h / 3.785412. Display units never affect limits.
