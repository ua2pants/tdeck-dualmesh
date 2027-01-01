# Detector Signature Provenance & Notes

This firmware remains **MIT licensed**. The passive BLE/Wi-Fi detector uses only
publicly documented protocol identifiers (Bluetooth SIG assigned UUIDs and company IDs,
IEEE MA-L OUI blocks, ASTM F3411 Remote ID, Google FMDN, and public vendor documentation).
No GPL-licensed code was copied.

## Data Sources & Cross-Checks
- **Bluetooth SIG Assigned Numbers** (16-bit Service UUIDs & Company Identifiers)
- **IEEE Registration Authority MA-L (OUI) Registry**
- **ASTM F3411-22a Standard Specification for Remote ID and Tracking** (BLE service data `0xFFFA`, Wi-Fi ASD-STAN vendor IE `FA:0B:BC` type `0x0D`)
- **Google Find My Device Network (FMDN) Fast Pair Specification** (UUID `0xFEAA`, frame types `0x40`/`0x41`)
- **Apple Find My / Offline Finding public protocol analyses** (company ID `0x004C`, type `0x12`, status bits `0x30`)
- **Axon Evidence public administration documentation** (`AB2-`/`AB3-`/`AB4-` pairing SSIDs)
- **SquachWatch-CYD `docs/DETECTIONS.md`** (cross-checked for identifier provenance and false-positive lessons; no code copied)
- **Flock-You (MIT)** and **Eye Spy (Apache-2.0)** public identifier lists

## Key False-Positive Safeguards Applied
- **Apple FindMy (`0x004C` type `0x12`)**: Checks `status & 0x30` and only reports `0x10` (AirTag) and `0x20` (Find My tag). Rejects `0x00` (iPhone/iPad/Mac) and `0x30` (AirPods).
- **Google Find Hub (`0xFEAA`)**: Shared with generic Eddystone retail beacons; elevates to High confidence only when service-data frame type is `0x40` (near owner) or `0x41` (separated).
- **Flock Safety**: Excludes generic Espressif OUIs and Samsung `48:27:EA`; matches Flock's own IEEE block `B4:1E:52`, `FS-<hex>` BLE names, and Flock SSIDs.
- **Raven / ShotSpotter**: Matches only the exact 5 service UUIDs (`0x3100`, `0x3200`, `0x3300`, `0x3400`, `0x3500`) rather than the entire range, plus OUI `D4:11:D6`.
- **Body cams**: Excludes fleet routers (Cradlepoint, Sierra Wireless AirLink).
- **Smart glasses**: Excludes Meta `0x058E` (Quest headsets).
