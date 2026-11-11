# Mode Change

An unsolicited message the device sends once an operating-mode change has been
**applied**: from then on the device routes and encodes data the way the new mode
does.

A [Set Operating Mode](operating-mode.md) response only says the change was
**accepted**. The device reports the new mode at once, but it rebuilds its routes
in a reconfiguration that runs afterwards, typically 0.5 to 1.5 seconds later.
Data that arrives in between still takes the old mode's routes. Wait for this
message before relying on the new mode.

## Command Ids

| Type | BST ID | BEM Id | Notes |
| -------- | ------- | ------- | --- |
| Command | N/A | N/A | This is an unsolicited message and is not commandable |
| Response | A0H | F5H | Sent once a mode change has been applied |

## BEM Header

The standard BEM Response Header. Its error code is always 0 (ES_NoError).

## BEM Data Block details

| Offset  | Description              | Size           |
| ------- | ------------------------ | ---------------|
| 0-1     | Operating mode now applied | 2 bytes (uint16_t, LE) |
| 2-5     | Baud rate of the link    | 4 bytes (uint32_t, LE) |

**Baud rate**: the bit rate of the link the message is sent on: the primary
serial interface's baud rate, or the CAN bit rate on the NMEA 2000 channel. It is 0
on any other link, such as a TCP data server or a second serial port.

Decoders should ignore any bytes after offset 5, so that the payload can grow.

## When it is sent

The device sends it when an operating-mode reconfiguration has finished **and no
other mode change is still queued**. If two changes are queued, only the
second one's completion is announced. A change can come from:

- a Set Operating Mode command;
- the web interface;
- the MODE pin, on products that have one;
- a Restore Defaults of the mode the device is in.

A product whose MODE pin selects a mode other than the stored one settles it
just after start-up, so with P-Codes enabled a host sees one Mode Change message
shortly after the [Startup Status](startup-status.md) at power-up. Until that
message, a Set Operating Mode of another mode is refused with -3694 (see
[Operating Mode](operating-mode.md)).

It goes to:

- **the host link that sent the Set Operating Mode command** (a serial or USB
  port, or a TCP data server connection), always, whatever that link's P-Code
  setting. It completes that host's own command. A host that sent the command
  more than once is told once.
- **every other unsolicited channel whose P-Codes are enabled**, like the System
  Status. A link that is also the requesting host gets one copy, not two.

A Set Operating Mode command that arrives over NMEA 2000 (PGN 126720), or
through the web API, has no host link to answer on, so only the P-Code-gated
copies are sent.

When the change alters the port or protocol of the TCP data server the requesting
host is connected to (switching into or out of an NSI mode, for example), the
device restarts its data servers and that connection is dropped, so the message
may not arrive on it. Reconnect and read the operating mode instead.

Devices that apply a mode change without a separate reconfiguration (the EMU-1)
never send this message, and accept a Set Operating Mode at any time.

Firmware that predates this message never sends it. A host that must also work
with such firmware should fall back to a time-out, a few seconds after the
Set Operating Mode response.

## Example

Operating mode 5 (CanPacket) applied, reported on a 115200-baud serial link:

| Offset | Field | Value | Description |
|--------|-------|-------|-------------|
| 0-1 | Operating mode | 05H 00H | 5 = CanPacket |
| 2-5 | Baud rate | 00H C2H 01H 00H | 0x0001C200 = 115200 |
