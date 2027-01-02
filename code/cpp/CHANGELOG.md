# Changelog

All notable changes to the Actisense C++ SDK are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- **Mode Change unsolicited message (BEM 0xF5): `messageType == "ModeChange"`.**
  A successful `setOperatingMode()` means the device *accepted* the mode. The
  device reports it at once, but it rebuilds its routes in a reconfiguration
  that runs afterwards, typically 0.5 to 1.5 s later, and until then data still
  takes the old mode's routes. Devices now announce the end of that
  reconfiguration with the Mode Change message. It always reaches the host that
  issued the set, whatever its P-Code setting, and reaches other links where
  P-Codes are enabled. The session decodes it into a typed `ParsedMessageEvent`
  with a new public `ModeChangeData` payload (`operatingMode`, `baudRate`),
  declared in `public/bem_responses/mode_change.hpp` and pulled in by
  `public/bem_responses/unsolicited.hpp`. `BemCommandId::ModeChange` names the
  id. 0xF5 used to fall through to the generic `"BEM_Response_F5"` event, but no
  earlier firmware ever sent it, so nothing could have depended on that. A
  payload shorter than 6 bytes still falls back to the generic event and
  reports `ErrorCode::MalformedFrame`. Firmware that predates the message never
  sends it: keep a time-out fallback for older devices. See
  `docs/DataFormats/Binary/bem-detail/mode-change.md` and
  `docs/bem-commands/unsolicited-messages.md`.

- **Set Operating Mode can now be refused while the device is reconfiguring.**
  A set of a *different* mode while an earlier change, or a configuration
  import, is still being applied is refused with device error -3694
  (`ES36_OPERATING_MODE_BUSY`), surfaced as `ErrorCode::BemDeviceError`, and
  nothing changes. A set repeating the mode already being applied is answered
  `Ok` without starting a second reconfiguration. `bemDeviceErrorMessage()` now
  names -3694 ("Operating mode change still being applied") and -3698 ("Operating
  mode not valid for this device"), so the callback's error text says why.
  Documented in
  `docs/DataFormats/Binary/bem-detail/operating-mode.md` and
  `docs/bem-commands/device-information.md`.

- **Port Inventory command (BEM 0x1B) — `RemoteDevice::getPortInventory()`.**
  A device numbers its communication ports three unrelated ways and, until now,
  a host could reconcile none of them from the wire: System Status reports
  traffic statistics in numbered independent-buffer slots whose meaning was
  never transmitted, Port Baudrate (0x17) addresses only port 0 (CAN) and
  port 1 (the serial host UART) and rejects every other number, and a
  multiplexer physically has up to seven labelled ports. One payload-free GET
  now returns a record per port carrying its name as printed on the case
  (`SERIAL`, `IN1`, `OUT1`, `CAN`), its media type, protocol, direction
  capability and **both** its session and store baud rates — plus the System
  Status slot and the Port Baudrate port number that reach it, or
  `kPortIndexNone` (0xFF) where neither does. That makes it the only way to
  read the rate of a port Port Baudrate cannot address, and the only way to
  label a statistics slot. New public types `PortInventoryEntry`,
  `PortInventoryResponse` and `PortInventoryResult` in
  `public/bem_responses/port_inventory.hpp`, with the sentinels exposed as
  predicates (`reportedInSystemStatus()`, `baudrateAddressable()`,
  `canReceive()`, `canTransmit()`, `hasSessionOverride()`) so application code
  never compares against `0xFF` directly. `PortInventoryAccumulator` merges an
  inventory spanning more than one message; in practice one message carries the
  whole list, which `PortInventoryResponse::isComplete()` confirms. See
  `docs/DataFormats/Binary/bem-detail/port-inventory.md` and the
  `docs/Guides/port-discovery-and-configuration.md` walkthrough.

- **`kBaudRateAdoptAlternate` (0xFFFFFFFC) Port Baudrate sentinel.** A third
  special value alongside `kBaudRateNoChange` and `kBaudRateDefault`, resolved
  against whichever field it is *not* written to. In the session field it
  adopts the stored rate as the live rate — combined with a literal store rate
  it forces the new rate over the running link as well as persisting it, and
  combined with `kBaudRateNoChange` in the store field it reverts a
  session-only override without the host needing to know the stored rate. In
  the store field it persists the current live rate: the "commit what I'm
  running" verb for a try-then-commit flow. Firmware without independent
  session/store behaviour rejects it as an invalid literal rate, which a host
  can use as a deterministic fallback signal rather than sniffing versions.
  `formatBaudrate()` renders it as "Adopt Alternate". Declared alongside
  `kBaudRateNoChange` and `kBaudRateDefault` in
  `public/bem_responses/port_baudrate.hpp`, so all three are reachable through
  `public/api.hpp` alone — previously they lived in an internal header, and a
  consumer following the `RemoteDevice::setPortBaudrate()` documentation could
  not name the value it told them to pass.

- **PGN enable-list verbs on `Session`.** `Session` can now configure
  and query the PGN enable lists of the gateway it is connected to:
  `getRxPgnEnable()`, `setRxPgnEnable()`, `setRxPgnEnableWithMask()`,
  `getTxPgnEnable()`, `setTxPgnEnable()`, `setTxPgnEnableWithRate()`,
  `activatePgnEnableLists()`, `defaultPgnEnableList()` and
  `getSupportedPgnList_All()`. These mirror the
  same-named `RemoteDevice` verbs, which act on a device reached over the
  NMEA 2000 bus; the new ones act on the locally-attached gateway. Previously
  this was possible only through SDK-internal headers, so a consumer of the
  public API could configure a *remote* device's filters but not their own
  gateway's.

- **`DeletePgnListSelector` is now a public type**, in
  `public/bem_responses/pgn_enable_lists.hpp` (reachable via `public/api.hpp`).
  It is the parameter of `defaultPgnEnableList()`, but `public/remote_device.hpp`
  had only forward-declared it — so a consumer using public headers alone could
  name the type yet never construct a value to pass. Purely additive: the enum
  and its values are unchanged.

- **NMEA 0183 command stream (`OpenOptions::commandStream`).** BEM device
  commands can now be carried inside proprietary `!PARLB` NMEA 0183 sentences
  as well as over the binary host link. `CommandStream::Bst` (the default, and
  the previous behaviour) suits gateways whose serial port speaks the Actisense
  binary protocol; `CommandStream::N183` supports gateways that emit NMEA 0183
  and cannot accept BST framing at all. Both streams carry exactly the same
  commands and produce the same responses — only the envelope differs, and
  every session verb behaves identically either way. On the 0183 stream, plain
  NMEA 0183 sentences arriving from the device are surfaced as `nmea0183`
  message events. Devices reached across the NMEA 2000 bus are still addressed
  via a `RemoteDevice` regardless of the stream, since that is a property of
  the target rather than the local link. See
  `docs/nmea0183-encapsulation.md`.
- **`OperatingMode::Iec450Mode1`.** New operating mode value 25,
  mirroring the firmware `OM_IEC450_MODE_1` — the IEC 61162-450/460 network
  mode introduced alongside (and mutually exclusive with) `NsiMode1`.
  `OperatingModeName()` reports it as "IEC 450 Mode 1".

- **Public unsolicited BEM payload headers.** The four typed
  unsolicited payloads and their enums now live in dedicated public headers —
  `public/bem_responses/system_status.hpp` (`SystemStatusData` +
  `IndividualBufferStats` / `UnifiedBufferStats` / `CanExtendedStatus`),
  `startup_status.hpp` (`StartupStatusData`, `StartupStatusFormat`),
  `error_report.hpp` (`ErrorReportData`, `ErrorReportVariant`) and
  `negative_ack.hpp` (`NegativeAckData`) — plus an aggregate
  `public/bem_responses/unsolicited.hpp`. A pure-public-API consumer can now
  name the payload type delivered with a typed unsolicited `ParsedMessageEvent`
  without reaching into internal `protocols/bem/bem_commands/*` headers. The
  wire-format decode/format helpers stay internal; **type names and namespaces
  are unchanged — only the include path is new** (mirrors the earlier
  relocation of the correlated-response structs).
- **`ParsedMessageEvent::origin`.** Typed unsolicited BEM events
  (`messageType` "StartupStatus" / "ErrorReport" / "SystemStatus" /
  "NegativeAck", plus the generic "BEM_Response_*" fallback) now carry an
  optional `ResponseOrigin` describing the responding device — `modelId` /
  `serialNumber` (from the BEM reply header) and the receive path
  (`n2kSourceAddress` / `TransportPath`). This restores the device identity that
  the typed payload structs omit, so a consumer of e.g. `SystemStatusData` can
  still tell *which* device produced it. `std::nullopt` for BST / NMEA 2000
  events.

### Changed

- **`HardwareProtocol` enum now carries the real on-wire codes.**
  The enumerators were renamed and renumbered to mirror the firmware
  `HardwareProtocol_e` wire values emitted in the Port Baudrate (0x17) response:
  `SerialNmea0183 = 0`, `SerialBst = 1`, `CanNmea2000 = 32`, `CanJ1939 = 33`,
  `EthernetBst = 64`, `EthernetNmea0183 = 65`, `EthernetOneNet = 66` (previously
  `Bst`/`Nmea0183`/`Nmea2000`/`Ipv4`/`Ipv6`/`RawAscii`/`N2kAscii` with invented
  values 0–6). The decoder previously surfaced every real device port as
  "Unknown" (e.g. an NGX-1 CAN port reports 0x20) or mislabelled it; it now
  decodes correctly. **Source-breaking rename of the public enumerators** —
  shipped in the 1.x line as a bug-fix correction, since the prior values never
  matched any device and so could not have been relied upon.
- **`public/api.hpp` is now a true umbrella header.** A single
  `#include "public/api.hpp"` now exposes the *entire* public surface — it
  aggregates every `src/public/*.hpp`, including the previously-omitted
  `pgn_encoders.hpp`, `remote_device.hpp`, `logging.hpp` and `ebl_writer.hpp` —
  matching the README's "single include gives access to the entire SDK" promise.
  A `public_api_umbrella_complete` guard test and a `test_api_umbrella`
  compile-proof keep it complete as new public headers are added.
- **Installed headers keep their `public/` path prefix.** The install
  step now maps `src/public/` → `include/public/` (previously
  `include/actisense/`), so an installed consumer adds `<prefix>/include` to the
  include path and writes `#include "public/api.hpp"` exactly as documented, and
  the headers' own `#include "public/…"` cross-references resolve against the
  install tree. *(Install-tree layout change — consumers that hard-coded
  `include/actisense/` must adjust; no released consumer existed.)*

- **Tx PGN Enable rate constants now carry the BST-BEM values.**
  `kTxRateDefault` was `0xFFFFFFFF` and documented as "use device default", but
  `0xFFFFFFFF` is the BST-BEM *do not change* value, so a caller asking for the
  default got no change at all. It is now `0xFFFFFFFE` (use defaults), which
  current firmware honours by restoring the PGN's library-defined rate. New
  constants `kTxRateDoNotChange` (`0xFFFFFFFF`), `kTxRateNonPeriodic`
  (`0xFFFF`) and `kTxRateDisabled` (`0`); `kTxRateEventDriven` is kept as a
  `[[deprecated]]` alias of `kTxRateDisabled`, because a rate of 0 does not
  make a PGN event-driven. `formatTxRate()` names all four. *(Source
  compatible, but a behaviour change for any caller passing `kTxRateDefault`:
  it now restores the default instead of leaving the rate alone.)* Firmware
  with the same ticket also starts refusing values it used to acknowledge
  without applying - an out-of-band rate, a priority above 7 - so a host may
  see error responses where it saw success before.

### Removed

- **`actisense_console` example removed.** The console demo was built
  against the private `SessionImpl` interface and internal `core/`, `protocols/`
  and `util/` headers, so it could not be reproduced by an external consumer and
  broke silently when public callback signatures changed. Its demonstrable
  surface (frame display, Get/Set operating mode, EBL capture) is already covered
  by the public-API-only `nmea_reader_console` and `pgn_transmitter` examples,
  which are now the canonical references. (Supersedes an earlier unreleased
  rewrite of the same example.)

### Documentation

- **PGN enable lists: a change applies and is saved without activate or
  commit.** `docs/bem-commands/pgn-enable-lists.md`, the PGN Enable List
  wire-protocol pages and the header comments said that a change waits for
  `activatePgnEnableLists()` and is lost on a power cycle unless committed.
  That is so only of the NGT-1 and NGW-1 (firmware 2.x), which also apply and
  save it by themselves about ten seconds after the last change, and restore
  both lists on Default whatever the selector says. Firmware 3.x, and PRO-MUX,
  PRO-BUF and PRO-NDC-1-E2K 2.x, apply each set at once and save it; activate
  and commit succeed and do nothing. Delete and Default apply at once, and
  firmware 3.x saves them from v3.150 (the 2.x releases up to v2.569 of those
  three do not). An EMU-1 saves no list change. No SDK behaviour changes.

- **65280 and 130816 switch a whole proprietary range.**
  `docs/DataFormats/Binary/bem-detail/` (Rx and Tx PGN Enable and the two
  enable list F2 pages) and `docs/bem-commands/pgn-enable-lists.md` now state
  that in firmware later than v3.206 an Rx or Tx PGN Enable naming a
  proprietary range's base PGN switches the whole range in that direction,
  and that the base itself is never enabled. What earlier firmware did
  differs by version, and the two PGN Enable pages say how.
- **Rx PGN Enable mask: `docs/bem-commands/pgn-enable-lists.md` no longer says
  the mask widens the match.** It said the mask form of `setRxPgnEnableWithMask()`
  widens the match from one PGN to a block, which contradicted the wire-protocol
  page and the function's own comment. The mask reports how wide a PGN's match
  is and a set cannot change it: only the declared width, `0xFFFFFFFE` or
  `0xFFFFFFFF` is accepted, and any other value is refused with the enable left
  unapplied. The `setRxPgnEnable()` and `setTxPgnEnable()` comments in
  `session.hpp` and `remote_device.hpp` now also note that a proprietary
  range's base PGN switches the whole range in firmware later than v3.206, and
  the `Session::setTxPgnEnable()` comment no longer says the set waits for
  `activatePgnEnableLists()`: a Tx PGN Enable is saved and applied at once.
- **Corrected the Hardware Protocol value table on the Port Baudrate page.**
  `docs/DataFormats/Binary/bem-detail/port-baudrate.md` listed `0` as BST, `1`
  as NMEA 0183, `2` as NMEA 2000 and `3-6` as reserved. Devices emit a banded
  enumeration instead — serial `0x00`-`0x1F`, CAN `0x20`-`0x3F`, Ethernet
  `0x40`-`0x5F` — so a third-party host implemented from that table swapped the
  two serial protocols and could not decode a CAN port at all. The SDK's own
  `HardwareProtocol` enum was already correct (see *Changed* above); only the
  specification was wrong. The page now carries the real table plus a note
  recording what it used to say, so a reader who built against the old text
  recognises their bug.
- **Port Baudrate store changes documented as auto-committing.** The page
  previously told hosts to follow a store change with Commit To EEPROM (0x01).
  Current-generation firmware commits every persistent configuration change at
  the point it is made, so that step is unnecessary; 0x01 remains registered
  and always succeeds so existing hosts keep working.
- **New `docs/Guides/` section**, linked from the documentation index, for
  task-oriented walkthroughs that tie several commands together. First entry is
  [Port discovery and configuration](../../docs/Guides/port-discovery-and-configuration.md):
  discover a device's ports by name, label its live traffic statistics, and set
  session or stored baud rates without hard-coding a port number.

- **Mandatory transmit PGNs cannot be switched off.**
  `docs/DataFormats/Binary/bem-detail/tx-pgn-enable.md` now states that a Tx
  PGN Enable Set with Enable `0x00` on a mandatory transmit PGN (the ISO
  protocol PGNs, 126208, 126464, 126720, Heartbeat 126993, Product Information
  126996 and Configuration Information 126998) is refused with
  `ES9_N2000_PGN_DENIED`, and that the transmit enable list never blocks these
  PGNs. Earlier firmware acknowledged the switch-off and left the PGN enabled.
  The PGN enable sweep integration test now leaves 126996 and 126998 out of
  its Tx-filter sweep (their Rx filter is still swept), and the comprehensive per-PGN device sweep counts a refused
  switch-off of a mandatory Tx PGN as stack-gated rather than a SET failure.

- **Tx PGN Enable page rewritten to describe the firmware as built.**
  `docs/DataFormats/Binary/bem-detail/tx-pgn-enable.md` now
  documents every Tx Rate and Tx Priority value and its result, the error code
  for each refusal, that a command is validated in full before any of it is
  applied, and the Heartbeat exception. It no longer describes rate 0 as
  "event-driven", no longer tells hosts to follow a change with Commit To
  EEPROM (the device saves it), and drops an error-code list that named codes
  this command never returns.

- **The Rx PGN Mask cannot be changed by a Set.**
  `docs/DataFormats/Binary/bem-detail/rx-pgn-enable.md` and
  `rx-pgn-enable-list-f2.md` now state that the mask reports the width of an
  entry's receive match and that Rx PGN Enable accepts only Do Not Change
  (`0xFFFFFFFF`), Use Defaults (`0xFFFFFFFE`) or the width the PGN's own
  definition declares. Any other mask is refused with
  `ES9_N2000_INVALID_PGN_MASK` and nothing in the command is applied, the
  Enable flag included. Earlier firmware accepted, stored and reported such a
  mask without receiving any differently, and lost it at the next restart. The
  pages, the F1 list example and the `setRxPgnEnableWithMask()` documentation
  no longer describe the mask as a source or address filter.

- **Mandatory receive PGNs cannot be switched off.**
  `docs/DataFormats/Binary/bem-detail/rx-pgn-enable.md` now states that an Rx
  PGN Enable Set with Enable `0x00` on a mandatory receive PGN (the ISO
  protocol PGNs 59904, 60160, 60416, 60928 and 65240, 126208, and 126720 with
  its addressed range) is refused with `ES9_N2000_PGN_DENIED`, and that in
  receive-all mode every receive PGN is mandatory. Earlier firmware
  acknowledged the switch-off and kept receiving the PGN. The PGN enable sweep
  integration test now leaves the mandatory receive PGNs out of its Rx-filter
  sweep, and the comprehensive per-PGN device sweep counts a refused Rx
  switch-off as stack-gated, as it already did for Tx.

- **A Tx Rate of 0 switches a PGN's transmissions off.**
  `docs/DataFormats/Binary/bem-detail/tx-pgn-enable.md` now states that a
  Tx PGN Enable Set with a Tx Rate of 0 stops the PGN being transmitted on
  every data virtual device while it stays enabled, listed in the Tx PGN List
  (126464) and answering an ISO Request or 126208 Request for it - what a
  126208 Transmission Interval of 0 does. A non-zero rate, Use Defaults, a
  Default or Delete Tx PGN Enable List, or a 126208 Restore Default lifts it.
  Earlier firmware stored and reported the 0 and kept transmitting.
- **A Tx Rate of 0 is refused on every PGN of a range.**
  `docs/DataFormats/Binary/bem-detail/tx-pgn-enable.md` now states that a Tx
  PGN Enable Set with a Tx Rate of 0 on a PGN of a proprietary range, a
  range's base PGN or a J1939 Catch All PGN is refused with
  `ES9_N2000_PGN_DENIED`, and nothing in the command is applied. The PGNs of a
  range share one transmission switch, so the 0 would not stop the PGN; Enable
  `0x00` on that PGN does. Earlier
  firmware stored and acknowledged a 0 on one PGN of a proprietary range; a
  unit that took one still reports it, sending it again is refused, and Use
  Defaults clears it.

### Guardrails

- **Example/public-header boundary is now enforced at build time.**
  Four checks, run under `ctest`, prevent the two boundary defects above from
  recurring: (a) a generalized static guard (`public_headers_no_internal_include`)
  rejects any internal include — `core/`, `transport/`, `platform/`, `util/`,
  `protocols/` — from a public header; (b) the same guard
  (`examples_no_internal_include`) enforces public-only includes in `examples/`;
  (c) a per-header self-containment compile sweep
  (`public_headers_selfcontained`) compiles every public header standalone; and
  (d) examples and the sweeps build against a public-only include path so
  internal headers are physically unreachable, not merely discouraged. Broadens
  the earlier `protocols/`-only guard.

### Fixed

- **`getHardwareInfo()` / `getProductInfo()` now work on NGT-1 and NGW-1
  gateways.** Those devices answer Product Info (BEM `0x41`) in the legacy
  five-message form, which the SDK understood only as a malformed
  single-message reply: the first 6-byte part failed the 138-byte length
  check and the remaining four parts were discarded by the one-shot response
  correlator, so the call returned `ErrorCode::MalformedFrame` and no device
  identity at all. The reply train is now reassembled by a new
  `ProductInfoAssembler`, placing each part by the BEM header Sequence ID
  (with a fallback to arrival order for firmware that leaves that byte at
  zero). Modern single-message devices are unaffected — they still complete
  on their single reply — and a result assembled from the legacy form is
  identified by `structureVariantId == 0`. Both the local `Session` verbs and
  the `RemoteDevice` ones reached over PGN 126720 are covered, as is the
  NMEA 0183 (`!PARLB`) command stream.

  One behavioural note for callers: because the legacy form has no
  end-of-train marker, the `timeout` argument now acts as the gap allowed
  *between* messages. A device that stops replying part-way through takes
  that timeout to report, where it previously failed immediately — and it now
  reports `ErrorCode::Timeout` with the fields that did arrive instead of
  nothing. A complete reply still completes as soon as its last part lands.

- **`getParamsPgnEnableLists()` now reports the right capacities, counts and
  sync state.** The response (BEM `0x4D`) was read with the wrong layout: most
  fields of `ParamsPgnEnableListsResponse` held another field's value, and
  `isSynced()` returned false on a device with nothing pending. The capacities,
  `isSynced()`, `isRxSynced()` and `isTxSynced()` now do what their
  documentation says. New fields carry the rest of the reply: `rxRealCount`,
  `rxRealCapacity` and `storeSyncStatus`, with the helper `isStoreSynced()`.
  Three things to check in existing code:
  - The device sends one count per list, so the session and active counts of a
    list are always equal. Use `isSynced()`, not a difference between them, to
    find a change that is not yet applied.
  - `rxSyncStatus` and `txSyncStatus` both hold the one hardware flag, with 0
    for synced as documented. Code that worked around the fault by testing for 1
    must change.
  - `txSyncStatus` used to hold the EEPROM flag. Use `isStoreSynced()` for that.

### Changed (breaking)

- **`ParsedMessageEvent` gained a trailing `std::optional<ResponseOrigin>
  origin` member.** Source-additive — existing code compiles
  unchanged — but it changes the layout/size of `ParsedMessageEvent` and the
  `EventVariant` that wraps it, so it is a binary-ABI break for consumers
  linking a pre-built SDK binary. Bump the binary version on the next release,
  per the precedent set by the 1.0.0 pimpl-handle ABI break.

- **`ParamsPgnEnableListsResponse` gained the trailing members `rxRealCount`,
  `rxRealCapacity` and `storeSyncStatus`.** Existing code compiles unchanged,
  except a structured binding that names every member. The structure is larger,
  so this too is a binary-ABI break for consumers linking a pre-built SDK
  binary.

### Migration

- **Unsolicited BEM messages (F0/F1/F2/F4) are delivered as *typed*
  `ParsedMessageEvent`s — `e.payload` is the decoded `*Data` struct, not a raw
  `BemResponse`.** Code that does `std::any_cast<const BemResponse&>(e.payload)`
  for these throws `std::bad_any_cast` (and any surrounding `catch` may swallow
  it silently, so the message appears to vanish). Dispatch on `messageType` and
  cast to the matching public payload instead:

  ```cpp
  if (auto* msg = std::get_if<ParsedMessageEvent>(&event);
      msg && msg->protocol == "bem" && msg->messageType == "SystemStatus") {
      const auto& status = std::any_cast<const SystemStatusData&>(msg->payload);
      if (msg->origin) { /* msg->origin->modelId, ->serialNumber */ }
      for (const auto& buf : status.individual_buffers_) { /* CAN load, etc. */ }
  }
  ```

## [1.0.0] - 2026-06-18

First public, SemVer-stable release. From 1.0.0 the `src/public/` API is
covered by Semantic Versioning; this release consolidates all accumulated
pre-1.0 breaking changes.

### Added

- **Public received-frame accessor `asReceivedFrame()`.** New
  `public/received_frame.hpp` exposes a `ReceivedFrame` (PGN, source,
  destination, priority, length, and a `std::span<const uint8_t>` data view)
  from a `ParsedMessageEvent`, returning `std::nullopt` for non-NMEA-2000
  events. Customer code can now read received PGN fields without reaching into
  internal `protocols/` headers. The data span is valid only for the duration
  of the event callback — copy the bytes to retain them.
- **New example: `nmea_reader_console`.** A minimal "NMEA Reader"
  built on `asReceivedFrame()`: it connects to a serial gateway, switches it to
  Rx-All (restoring the prior mode on exit), and renders a live, in-place table
  of received PGNs — one row per PGN+source — with Src/Dst/PGN/Priority/Length/
  Data(hex) columns. Includes a framework-agnostic `PgnTableModel` designed to
  back a future Qt or native GUI.
- **`Api::openWithTransport()` lets callers supply their own transport.**
  The transport abstraction `ITransport` is now part of the public
  surface (`public/transport.hpp`); `openWithTransport(options, transport, …)`
  opens a session over a caller-provided `ITransport` instead of the built-in
  `TransportKind` selection, so the SDK can be driven over a custom transport
  (e.g. a test harness bridging to an emulated device). `Api::open()` now
  delegates to it. A null transport or null `onOpened` reports
  `ErrorCode::InvalidArgument`; a failed transport open propagates the failure
  code. The change is additive — existing `Api::open()` behaviour is unchanged.
- **`CanPacket` (5) and `CanPacketAscii` (6) added to the public
  `OperatingMode` enum.** These let an SDK client request the NGX
  raw-CAN modes the firmware implements (firmware 3.078 and later), in which the device
  bridges `SystemNames::CAN` ↔ the serial host link as BST-95 (`CanPacket`)
  or CAN-ASCII (`CanPacketAscii`). The values match firmware
  `OperatingModeCodes.h`, and `OperatingModeName()` now returns
  `"CAN Packet Mode"` / `"CAN Packet ASCII Mode"`. The change is additive —
  existing modes are unaffected.
- **`NgTransferRawMode = 3` redocumented.** Mode 3 is no longer raw CAN
  (firmware now treats it as a spare/legacy slot, `OM_NGTransferSpareMode`);
  raw CAN transfer moved to `CanPacket` (5) / `CanPacketAscii` (6). The
  enum value is **retained** for public-API stability, but its documentation
  now marks it legacy — new code should target `CanPacket`.

### Changed

- **BEM device errors now report `ErrorCode::BemDeviceError` instead of
  `ErrorCode::UnsupportedOperation`.** When a device answers a BEM
  command with a non-zero ARL error code in the response header, the callback
  now receives `ErrorCode::BemDeviceError` with the raw signed ARL code and its
  description in the message (e.g. `"Device error -995 (PGN not on enable list
  (disabled))"`), rather than the historic catch-all `UnsupportedOperation`
  that masked every device rejection. This is what surfaced for a customer
  calling `getRxPgnEnable` for PGNs 60928 / 126996 on an NGT-1 that has those
  PGNs Rx-disabled (`ES9_N2000_PGN_NOT_ON_LIST`, -995) or absent from its
  NMEA 2000 library (`ES9_N2000_PGN_NOT_IN_LIBRARY`, -997) — both correct
  firmware responses that were being mis-reported. `bemDeviceErrorMessage()`
  gains descriptions for the PGN-enable-list ARL codes. Callers branching on
  `UnsupportedOperation` for BEM replies should switch to `BemDeviceError`.
- **`NgTransferRxAllMode` (Rx-All) documentation clarified for NGX.**
  Current NGX firmware (verified on fw 3.085) silently drops the ISO control
  PGNs 59904 (ISO Request) and 59392 (ISO ACK) from the bus-to-host stream in
  Rx-All mode, despite the mode being documented as forwarding "all PGNs"; an
  NGT-class gateway forwards them and ISO Address Claim (60928) is forwarded by
  both. The `OperatingMode` enum documentation and the "Receiving NMEA 2000"
  guide now call out this NGX-specific gap. A two-gateway bench
  characterisation test (`test_rxall_pgn_filter_git107`) records the behaviour.
  Documentation only — no API, wire, or behaviour change. The underlying NGX
  firmware behaviour is tracked separately.

### Changed (breaking)

- **BEM response data structures relocated to `public/bem_responses/`.**
  The public header `public/bem_callbacks.hpp` no longer pulls in
  any internal `protocols/bem/bem_commands/*` headers. The decoded
  response/result structs it references (`ProductInfoResponse`,
  `PortBaudrateResponse`, `RxPgnEnableListF2Result`, `EchoResponse`, …) now
  live in dedicated public headers under `public/bem_responses/`. **Type names
  and namespaces are unchanged — only the include path moves.** Code that
  includes `public/bem_callbacks.hpp`, `public/session.hpp` or
  `public/remote_device.hpp` is unaffected; only code that reached directly
  into the internal `protocols/bem/bem_commands/*` headers for those structs
  needs to switch to the matching `public/bem_responses/*` header. See the
  Upgrading guide below.
- **`OperatingMode` enumerators renamed `OM_*` → PascalCase.** Clean
  break — the old `OM_*` names are removed outright, with no deprecation
  aliases. The enum type (`OperatingMode`), its scoping, and every numeric
  value are unchanged, so this is a pure compile-time rename with no wire or
  ABI impact (persisted/wire numeric mode codes stay valid). The full old→new
  mapping is in the Upgrading guide below.
- **Single unified `ErrorCode` surface.** The separate
  `TransportErrorCode` and `ProtocolErrorCode` enums — each with its own
  `std::error_category` — have been removed. Their fine-grained diagnostics are
  appended to the single public `ErrorCode` enum in `public/error.hpp`, behind
  one `std::error_category` (`sdkErrorCategory()`). The coarse codes
  (values 0–15) keep their values; transport (`Transport*`) and protocol
  (`Bdtp*`/`Bst*`/`Bem*`) diagnostics follow, terminated by a `Count` sentinel.
  `ErrorCode` is append-only from here. Public callbacks already delivered
  `ErrorCode`, so consumers using only public headers are unaffected.
- **ABI hardening: `Session` and `RemoteDevice` are now `final`, non-polymorphic
  pimpl handles.** Both classes were pure-abstract interfaces (14 and
  36 pure virtuals); they are now move-only `final` classes whose only data
  member is a `std::unique_ptr<Impl>`, with non-virtual methods that forward to
  the implementation. This gives the MIT binary SDK a stable ABI — adding a verb
  appends a member symbol instead of mutating a vtable, so `sizeof` is one
  pointer and shipped-binary layout is unaffected by future growth. All public
  method signatures and the `Api` facade / `Session::openRemote` return and
  callback types are unchanged, so source compiles unmodified; this is a
  one-time intentional ABI break (binary version bumped to 0.5.0). A
  compile-time `static_assert` guard (`tests/unit/test_abi_layout.cpp`) locks the
  final / non-polymorphic / one-pointer / move-only properties in place.

### Removed (breaking)

- **`Session::asyncRequestResponse()` and `Session::cancel()` have been
  removed from the public interface**, along with the `RequestHandle` struct
  and `RequestCompletion` callback typedef. The generic request/response path
  was never wired up to a correlator: successful responses could not be
  matched back to the returned `RequestHandle`, and the `timeout` parameter
  was ignored. Only the cancel/close paths fired the completion (always with
  `ErrorCode::Canceled`), making the API a footgun for any caller who
  expected an actual response or timeout. Callers wanting fire-and-forget
  should use `asyncSend()`; callers needing correlated request/response
  should use the typed BEM helpers on `SessionImpl` (e.g. `getProductInfo`,
  `sendBemCommand`). The generic path may return once a real correlator is
  implemented for non-BEM protocols.

### Changed (breaking) — API review cleanup

- **`Session::asyncSend()` now takes a `Session::SendProtocol` enum
  (`Bst`/`Raw`) instead of a `const std::string&` selector.** The stringly-typed
  selector silently treated any unrecognised value as `"raw"`; the enum makes the
  choice explicit and typo-proof. Replace `asyncSend("bst", …)` with
  `asyncSend(Session::SendProtocol::Bst, …)` and `"raw"` with `SendProtocol::Raw`.
- **`Version::toString()` now returns `std::string` (was `const char*`).** The
  old form returned a pointer into a `thread_local` buffer that was overwritten
  by the next call on the same thread — easy to alias by accident. The owning
  string removes the hazard.
- **`setLogger()` now takes `std::shared_ptr<ILogger>` (was `ILogger*`).** The SDK
  shares ownership so an installed logger stays alive while active; callers no
  longer have to manually outlive every logging thread. The lock-free `logger()`
  read path is preserved.
- **`ErrorCode` gained an explicit `int32_t` underlying type, a new
  `BemDeviceError` enumerator (device-reported BEM error), and a trailing `Count`
  sentinel.** `BemDeviceError` was referenced in docs but missing from the enum.
- **`Api::resolveHostAsync()` is now `[[deprecated]]`.** It is an unimplemented
  stub that always reports `ErrorCode::UnsupportedOperation`; kept (not removed)
  because the symbol is compiled by internal consumers.

### Fixed — API review cleanup

- **`Session::metrics()` now reflects real activity.** The `MetricsCollector`
  `record*` methods were never called, so the public metrics surface always read
  zero. Bytes/calls sent and received, frames parsed/dropped, BEM
  commands/responses/timeouts/device-errors, latency and framing/checksum errors
  are now recorded along the live data path (covered by `test_session_metrics`).
- **`framesReceived()` no longer under-reports.** It now counts BEM-response
  frames as well as plain BST frames.
- **Serial transport robustness.** Added a mutex around the shared Windows write
  `OVERLAPPED`; the Windows recv `WAIT_FAILED` path now cancels I/O and stops
  rather than busy-spinning; the POSIX read path now stops on peer-close
  (`read()==0`) and hard I/O errors instead of spinning; POSIX `VTIME` no longer
  truncates a sub-100 ms read timeout to 0.
- **Frame encoders reject oversized payloads** instead of silently truncating:
  `BstFrame::create93/94/95` bound the 8-bit store length and `createD0` bounds
  its 16-bit length; the BDTP Type 2 decoder sanity-bounds the 16-bit length
  field against `kBdtpMaxFrameSize`.
- **Echo response decode** rewritten to avoid a latent unsigned underflow.
- **Windows serial enumeration** pinned to the ANSI registry/SetupAPI calls so it
  compiles regardless of the project's UNICODE/MBCS setting.
- Removed a dead BEM sequence counter; documented the BEM correlator's
  single-Rx-thread invariant and the destructor's callback reentrancy contract;
  added a `Session::close()` self-join guard for callback-initiated close.

### Tests

- **Black-box NGX CAN Packet routing integration test.** New
  `tests/integration/test_can_packet_mode.cpp` drives a real NGX into each CAN
  Packet mode via the SDK and proves the device behaviour as a black box: GET
  baseline → scope-guarded SET → GET-verify → CAN→serial (await a BST-95
  `ParsedMessageEvent` via the event callback) → serial→CAN (emit a BST-95
  frame via `asyncSend("bst", …)`) → BEM Echo (0x18) in-mode → restore the
  baseline, for both `CanPacket` and `CanPacketAscii`. Opt-in via
  `ACTISENSE_TEST_PORT` (a real NGX on a live N2K bus); skips cleanly headless
  so CI stays green. A no-hardware run against the Product Emulator is planned
  as a follow-up. Unit coverage for the two new modes (encode +
  `OperatingModeName`) added to `tests/unit/test_operating_mode.cpp`.

- **Remote BEM sweep: re-enabled NGX-only cases against an NGX-as-remote rig.**
  `test_bem_remote_device.cpp` now ports the two NGX-gated
  cases that the original baseline sweep deliberately deferred — `OperatingMode_NGConvertNormalMode_RoundTrip`
  (NGW-style 2000→0183 conversion-mode round-trip) and
  `SetOperatingMode_RejectsBuffer1OnNgx` (firmware must reject buffer/combiner
  modes on NGX-class hardware). The fixture gains
  `expectedRemoteHardwarePortCount()` so `GetPortBaudrate` now checks the
  remote's reported port count against the model's canonical hardware
  count; currently emits a diagnostic rather than
  asserting because NGX-as-remote hits a wrap-path mismatch tracked
  separately as a firmware issue. Both new NGX-only tests skip-gate on
  `remoteIsNgx()` so the baseline rig (NGT-as-remote) is unaffected. Default `ACTISENSE_TEST_PORT` is now `COM5` (the dev bench's
  local-NGX); override as before for other rigs. File-header rig
  documentation rewritten to enumerate both supported topologies.

### Upgrading to 1.0.0

This is the SemVer baseline. If you were building against a pre-1.0 beta SDK,
apply these one-time source changes; after that the public API is stable under
SemVer.

**1. BEM response struct includes** — only if you `#include`d the
internal command headers directly:

```cpp
// Before
#include "protocols/bem/bem_commands/product_info.hpp"
// After
#include "public/bem_responses/product_info.hpp"
```

Type names are unchanged (`ProductInfoResponse`, etc.). If you only include
`public/bem_callbacks.hpp` (or `session.hpp` / `remote_device.hpp`), no change
is needed.

**2. `OperatingMode` enumerator rename** — replace every
`OperatingMode::OM_*` with its PascalCase name. Values are unchanged.

| Old (`OM_*`)             | New (PascalCase)       | Value      |
|--------------------------|------------------------|------------|
| `OM_UndefinedMode`       | `UndefinedMode`        | 0          |
| `OM_NGTransferNormalMode`| `NgTransferNormalMode` | 1          |
| `OM_NGTransferRxAllMode` | `NgTransferRxAllMode`  | 2          |
| `OM_NGTransferRawMode`   | `NgTransferRawMode`    | 3 (legacy) |
| `OM_NGConvertNormalMode` | `NgConvertNormalMode`  | 4          |
| `OM_CanPacket`           | `CanPacket`            | 5          |
| `OM_CanPacketASCII`      | `CanPacketAscii`       | 6          |
| `OM_BUFFER_1`            | `Buffer1`              | 16         |
| `OM_BUFFER_2`            | `Buffer2`              | 17         |
| `OM_BUFFER_3`            | `Buffer3`              | 18         |
| `OM_AUTOSWITCH_DIRECT`   | `AutoswitchDirect`     | 19         |
| `OM_AUTOSWITCH_SMART`    | `AutoswitchSmart`      | 20         |
| `OM_COMBINE_1`           | `Combine1`             | 21         |
| `OM_COMBINE_2`           | `Combine2`             | 22         |
| `OM_TEST_1`              | `Test1`                | 23         |
| `OM_NSI_MODE_1`          | `NsiMode1`             | 24         |
| `OM_LAST`                | `LastStandard`         | 253        |
| `OM_NORMAL`              | `Normal`               | 512        |
| `OM_PREDEFINED_MODE_1`   | `PredefinedMode1`      | 40000      |
| `OM_PREDEFINED_MODE_2`   | `PredefinedMode2`      | 40001      |
| `OM_PREDEFINED_MODE_END` | `PredefinedModeEnd`    | 40255      |
| `OM_USER_START`          | `UserStart`            | 50000      |
| `OM_USER_1`              | `User1`                | 50000      |
| `OM_USER_2`              | `User2`                | 50001      |
| `OM_USER_3`              | `User3`                | 50002      |
| `OM_USER_4`              | `User4`                | 50003      |
| `OM_USER_5`              | `User5`                | 50004      |
| `OM_USER_LAST_DEFINED`   | `UserLastDefined`      | 50005      |
| `OM_USER_END`            | `UserEnd`              | 59999      |
| `OM_NULL`                | `Null`                 | 65535      |

Note: `NgTransferRawMode` (3) is retained but legacy — mode 3 is no longer raw
CAN; use `CanPacket` (5) / `CanPacketAscii` (6) for raw CAN transfer.

**3. Error codes** — only if you referenced the removed
`TransportErrorCode` / `ProtocolErrorCode` enums or their categories; switch to
`ErrorCode` and `sdkErrorCategory()`:

```cpp
// Before
TransportErrorCode::PortBusy
ProtocolErrorCode::BdtpFrameCorrupted
// After
ErrorCode::TransportPortBusy
ErrorCode::BdtpFrameCorrupted
```

All callbacks already deliver `ErrorCode`; no signature changes.

**4. Session / RemoteDevice ABI** — rebuild your application against
the 1.0.0 headers (one-time ABI break). Idiomatic use via
`std::unique_ptr<Session>` and `->` needs no source change; do not attempt to
subclass `Session` / `RemoteDevice` (now `final`).

## [0.4.0] - 2026-04-19

### Changed (potentially breaking)

- **`ExtendedError::deviceMessage` and `ExtendedError::context` are now
  `std::string` instead of `std::string_view`.** They own their storage, so an
  `ExtendedError` can be safely copied out of an `ExtendedErrorCallback` and
  retained for later inspection. Previously the views could dangle the moment
  the callback returned. `ExtendedError::isError()` and `isDeviceError()` are
  no longer `constexpr` (`std::string` is not yet a literal type).

### Fixed (thread-safety)

- **`Version::toString` no longer races between threads.** The shared static
  output buffer was replaced with a `thread_local` buffer; the returned
  `const char*` is valid until the next call on the same thread.
- **Global logger state (`gLogger`, `gGlobalLogLevel`, `gCategoryLogLevels`)
  is now atomic.** `setLogger` uses release ordering, `logger()` uses acquire,
  and the level getters/setters use relaxed ordering. `setLogger` is now safe
  to call concurrently with logging from other threads (previously documented
  as not thread-safe). The supplied logger must still outlive any thread that
  may still be logging through it.
- **`StderrLogger` thresholds (`threshold_`, `categoryThresholds_[]`,
  `showLocation_`) are atomic.** `isEnabled()` is now lock-free on the hot
  path; the internal mutex is reduced to serialising the `fputs` write.

## [0.3.0] - 2026-04-18

### Build

- Bumped minimum GoogleTest version to **1.17.0** (fetched via `FetchContent`
  when not available locally). Required because MSVC 19.50 (Visual Studio 2026)
  has broken test registration with GoogleTest versions earlier than 1.17.
- Switched unit-test registration from a single `add_test` per binary to
  `gtest_discover_tests`, so each `TEST`/`TEST_F` is registered individually
  with CTest. `ctest -N` now lists every test case instead of just the binary.
- Forced `gtest_force_shared_crt=ON` on Windows FetchContent builds to match
  the host project's CRT and avoid `LNK2038` when linking the tests.

### Fixed

- **Serial + loopback transport: completion callbacks no longer fire under
  the transport's internal locks.** `LoopbackTransport` (all entry points) and
  `SerialTransport::close` / `SerialTransport::processAsyncOperations` now
  collect pending completions while locked, release the lock, then invoke
  them. Removes a class of deadlocks where a user handler re-entered the
  transport (for example calling `asyncRecv` or `close` from inside a prior
  completion).
- **Serial transport (Windows): pending overlapped read is cancelled on
  read-thread exit.** If the read loop exits while a read is still in flight
  (for example because `close()` was called during a `WAIT_TIMEOUT`),
  `CancelIo` is issued and `GetOverlappedResult(..., TRUE)` is used to wait
  for the kernel to release the OVERLAPPED + buffer before the event handle
  is closed.
- **Serial transport (POSIX): `close()` can no longer hang forever.** The read
  thread now uses a bounded `select()` timeout (capped at 100 ms, with a zero
  `readTimeoutMs_` treated as "use the default poll interval"), so
  `stopRequested_` is observed promptly and `join()` returns in bounded time.
- **Serial transport: `open()` partial-failure no longer leaks the platform
  handle.** If `configurePort()` fails, the Windows `HANDLE` /
  `writeOverlapped_.hEvent` or the POSIX `fd_` is torn down directly instead
  of relying on `close()`, which previously short-circuited because
  `isOpen_` was still `false`.

### Documentation

- Added this `CHANGELOG.md`.
- Updated `docs/README.md` to document the new GoogleTest minimum version.

## [0.2.0]

Prior pre-release work; no changelog entry was kept.

## [0.1.0]

Initial pre-release.
