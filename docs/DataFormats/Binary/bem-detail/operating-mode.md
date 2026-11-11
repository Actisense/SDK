# Get / Set Operating Mode

## Command Ids

| Type | BST ID | BEM Id |
| -------- | ------- | ------- |
| Command | A1H | 11H |
| Response | A0H | 11H |

## BEM Data Block details

The data block contains the 16-bit, little-endian encoded representation of the device's Operating mode.

| Offset  | Description              | Size           |
| ------- | ------------------------ | ---------------|
| 0-1     | Operating Mode           | 2 bytes (16-bit LE) |

### Example - Get Operating Mode

| Offset | Field | Value | Description |
| -------- | ------- | ------- | ------------- |
| 0 | BST ID | A1H | Operating Mode BEM command |
| 1 | BST Length | 1 | Only the BEM ID is included |
| 2 | BEM Id | 11H | Operating Mode identifier |
| 3+ | Data Block | (empty) | No data required for Get request |

### Example - Set Operating Mode

Here, we're setting the operating mode (OM) to 2 "NGTransferRxAllMode"

| Offset | Field | Value | Description |
|--------|-------|-------|-------------|
| 0 | BST ID | A1H | Operating Mode BEM command |
| 1 | BST Length | 3 | BEM ID + 2-byte mode value |
| 2 | BEM Id | 11H | Operating Mode identifier |
| 3 | Operating Mode Low Byte | 02H | OM & 0xFF = 2 & 0xFF = 0x02 |
| 4 | Operating Mode High Byte | 00H | OM >> 8 = 2 >> 8 = 0x00 |

## Accepted is not applied

The response to a Set reports the new mode at once, but the device only
rebuilds its routes in a reconfiguration that runs afterwards, typically 0.5 to
1.5 seconds later. Until then, data still takes the old mode's routes. The
device sends the unsolicited [Mode Change](mode-change.md) message (F5H) to the
host that sent the Set once the change has been applied.

## Refused while the device is reconfiguring

A Set of a **different** mode, received while an earlier mode change or a
configuration import is still being applied, is refused, and nothing changes.
The response's BEM header carries error code -3694 (`ES36_OPERATING_MODE_BUSY`,
FFFFF192H as a 32-bit value). Its data block holds the mode the device is in or
is switching to. Wait for the Mode Change message, or retry after a second or
two.

This can also happen just after power-up: a product whose MODE pin selects a
mode other than the stored one applies it
then, and announces it with the Mode Change message.

A Set naming the mode that is **already being applied** is treated as a repeat:
it is answered with no error, does not start a second reconfiguration, and its
host also gets the Mode Change message. During a configuration import, every
Set is refused.

Firmware that predates this rule accepts a Set at any time, and each one
queues a full reconfiguration.
