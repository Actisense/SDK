# PGN List & Enable Commands

Commands that report the firmware-supported PGN set, read and configure
per-direction enable state, and manage the Rx/Tx enable lists. On current
devices a change applies at once and the device saves it: no activate or
commit command is needed. Older firmware differs, as
[When a change takes effect](#when-a-change-takes-effect) describes.

The core verbs exist on both **`Session`** (the locally-attached gateway's
own forwarding filters) and **`RemoteDevice`** (a device reached over the
NMEA 2000 bus). A few extras are `RemoteDevice`-only:

| Command | BEM ID | Public verbs | Handles |
| ------- | ------ | ------------ | ------- |
| Get Supported PGN List | `0x40` | `getSupportedPgnList_All()`; per-chunk `getSupportedPgnList()` | both; per-chunk `RemoteDevice` only |
| Get/Set Rx PGN Enable | `0x46` | `getRxPgnEnable()`, `setRxPgnEnable()`, `setRxPgnEnableWithMask()` | both |
| Get/Set Tx PGN Enable | `0x47` | `getTxPgnEnable()`, `setTxPgnEnable()`, `setTxPgnEnableWithRate()` | both |
| Delete PGN Enable Lists | `0x4A` | `deletePgnEnableLists()` | `RemoteDevice` |
| Activate PGN Enable Lists | `0x4B` | `activatePgnEnableLists()` | both |
| Default PGN Enable List | `0x4C` | `defaultPgnEnableList()` | both |
| Params PGN Enable Lists | `0x4D` | `getParamsPgnEnableLists()` | `RemoteDevice` |
| Rx PGN Enable List F2 | `0x4E` | `getRxPgnEnableListF2()` (full-list read) | `RemoteDevice` |
| Tx PGN Enable List F2 | `0x4F` | `getTxPgnEnableListF2()` (full-list read) | `RemoteDevice` |

---

## When a change takes effect

A change made with `0x46`, `0x47`, `0x4A` (Delete) or `0x4C` (Default) edits
the enable list of the device's current operating mode. What happens next
depends on the firmware:

| Firmware | The change applies | The change is saved |
| -------- | ------------------ | ------------------- |
| 3.150 and later | At once | At once, by the device |
| 3.x before 3.150, and PRO-MUX, PRO-BUF and PRO-NDC-1-E2K 2.x releases up to 2.569 | At once | `0x46` and `0x47`: at once. Delete and Default: not on their own, so a restart brings the previous list back unless a later `0x46` or `0x47` set saved the list |
| NGT-1 and NGW-1 (2.x) | `0x46`, `0x47` and Delete: on Activate. Default: at once | `0x46`, `0x47` and Delete: on Commit-To-EEPROM. The device also applies and saves them by itself about ten seconds after the last change. Default: at once |

On every device but the NGT-1 and NGW-1, `activatePgnEnableLists()` and
`commitToEeprom()` succeed and do nothing, so code written for those two can run
unchanged. `commitToEeprom()` is a `RemoteDevice` verb and a `Session` has none:
a directly connected NGT-1 or NGW-1 saves by its own ten-second save.

Two more cases are not saved:

- An EMU-1 saves no enable-list change. An Rx set lasts until the next
  restart, and from firmware 3.150 a Tx set, Delete and Default are refused.
- An Rx Delete on a device in a mode that receives every PGN lasts until the
  next restart, because the mode receives every PGN again each time it starts.
  NGT Transfer Rx All is such a mode; on some gateways so are the W2K Normal,
  User and CAN-packet modes.

---

## Get Supported PGN List (`0x40`)

Returns the list of NMEA 2000 PGNs that the device's firmware is built to
handle. This is **read-only** and reflects firmware capability, not the
session enable state — use the `0x46`/`0x47`/`0x4E`/`0x4F` commands below to
inspect or change which of those supported PGNs are currently active. Note
that on a gateway this reports the PGNs the device itself *produces as a bus
node*, not the set it will forward — the Tx enable list is the forwarding
filter. Wire-protocol detail:
[supported-pgn-list.md](../../../../docs/DataFormats/Binary/bem-detail/supported-pgn-list.md).

The response is multi-message on the wire; the `_All` verb walks the
sub-lists end-to-end and delivers one merged result:

```cpp
void getSupportedPgnList_All(std::chrono::milliseconds perGetTimeout,
                             SupportedPgnListResultCallback callback);
```

```cpp
session->getSupportedPgnList_All(std::chrono::seconds(2),
    [](ErrorCode code, std::string_view,
       std::optional<SupportedPgnListResult> result, ResponseOrigin) {
        if (code == ErrorCode::Ok && result) {
            for (const auto& e : result->entries) {
                /* e.pgnIndex (device-local index), e.pgn */
            }
        }
    });
```

`SupportedPgnListResult` (`public/bem_responses/supported_pgn_list.hpp`)
carries the device's NMEA 2000 database version, the total list size, and
the merged `(pgnIndex, pgn)` rows in device order. The per-chunk
`getSupportedPgnList(pgnIndex, transferId, …)` form on `RemoteDevice` fetches
a single sub-list if you need to drive the walk yourself.

---

## Per-PGN: Rx PGN Enable (`0x46`)

Reads or sets the enable flag for a single Rx PGN. The mask form also names the
entry's PGN Mask, which reports how wide the match is; a set cannot change it.
Wire-protocol detail:
[rx-pgn-enable.md](../../../../docs/DataFormats/Binary/bem-detail/rx-pgn-enable.md).

```cpp
void getRxPgnEnable(uint32_t pgn, std::chrono::milliseconds timeout,
                    RxPgnEnableCallback callback);

void setRxPgnEnable(uint32_t pgn, uint8_t enable, std::chrono::milliseconds timeout,
                    BemResultCallback callback);

void setRxPgnEnableWithMask(uint32_t pgn, uint8_t enable, uint32_t mask,
                            std::chrono::milliseconds timeout,
                            BemResultCallback callback);
```

`pgn` is the 24-bit PGN value. `enable` is `0` = disabled, `1` = enabled,
`2` = respond mode (matching the `RxPgnEnableFlag` enum delivered in the
get response, `public/bem_responses/rx_pgn_enable.hpp`).

The PGN Mask reports how wide the entry's match is, which comes from the PGN's
own definition. A get returns one of four widths (Source Address is always
"do not care"):

| Mask | Fields matched | PGNs covered |
| ------ | -------------- | ------------ |
| `0x03FFFF00` | R, DP, PDU Format, PDU Specific | 1 |
| `0x03FF0000` | R, DP, PDU Format | 256 |
| `0x03F00000` | R, DP, top 4 bits of PDU Format | 4096 |
| `0x03000000` | R, DP | 65536 |

In current firmware a set cannot change the width (older firmware differed; the
wire-protocol page says how). `mask` accepts exactly three values: the width
the PGN's definition declares (the value a get returns), `0xFFFFFFFE` (use
defaults, which names that same width) or `0xFFFFFFFF` (leave the mask
unchanged). Any other value is refused with `ES9_N2000_INVALID_PGN_MASK`, and
the `enable` in the same call is not applied either. To change only the enable,
use `setRxPgnEnable()`.
[When a change takes effect](#when-a-change-takes-effect) says when a set
applies and is saved.

`0x0FF00` (65280) and `0x1FF00` (130816) are the switches for the two
manufacturer proprietary ranges: in firmware later than v3.206, `enable` on
either switches reception of the whole range on or off.

---

## Per-PGN: Tx PGN Enable (`0x47`)

The transmit counterpart, but **not** a mirror of the Rx variant: there is no
mask form. Every transmitted PGN needs its own control object for its
fast-packet sequence ID, transmit rate and transmit priority, so every PGN of a
proprietary range cannot be enabled in one call: each must be enabled individually,
proprietary PGNs included. The "with rate" form sets a transmission interval
(milliseconds) for periodic PGNs.

The base PGN of a proprietary range, `0x0FF00` (65280) or `0x1FF00` (130816),
is the exception. In firmware later than v3.206 it switches its whole range:

- `enable` = 0 disables every PGN of the range.
- `enable` = 1 keeps the PGNs already enabled in the range. If there are none,
  it enables the product's default PGNs for the range; most products have none,
  and a get of the base then still reports it disabled.
- The base itself is never enabled.

What earlier firmware did with a base differs by version; the wire-protocol
page below says how.

Wire-protocol detail:
[tx-pgn-enable.md](../../../../docs/DataFormats/Binary/bem-detail/tx-pgn-enable.md).

```cpp
void getTxPgnEnable(uint32_t pgn, std::chrono::milliseconds timeout,
                    TxPgnEnableCallback callback);

void setTxPgnEnable(uint32_t pgn, uint8_t enable, std::chrono::milliseconds timeout,
                    BemResultCallback callback);

void setTxPgnEnableWithRate(uint32_t pgn, uint8_t enable, uint32_t txRate,
                            std::chrono::milliseconds timeout,
                            BemResultCallback callback);
```

```cpp
/* Send PGN 129025 (Position Rapid Update) every 100 ms */
session->setTxPgnEnableWithRate(129025, /* enable */ 1, /* txRate ms */ 100,
                                std::chrono::seconds(3),
    [](ErrorCode code, std::string_view msg, ResponseOrigin) { /* ... */ });
```

The get response (`TxPgnEnableResponse`,
`public/bem_responses/tx_pgn_enable.hpp`) reports the current enable state,
Tx rate, and CAN priority for the PGN.

---

## Bulk: PGN Enable List F2 (`0x4E` / `0x4F`)

The F2 ("Format 2") reads return the entire enable list. The multi-message
wire exchange is aggregated inside the SDK; the callback fires once with the
merged result. Exposed on `RemoteDevice`:

```cpp
void getRxPgnEnableListF2(std::chrono::milliseconds inactivityTimeout,
                          RxPgnEnableListF2ResultCallback callback);

void getTxPgnEnableListF2(std::chrono::milliseconds inactivityTimeout,
                          TxPgnEnableListF2ResultCallback callback);
```

Wire-protocol detail:
[rx-pgn-enable-list-f2.md](../../../../docs/DataFormats/Binary/bem-detail/rx-pgn-enable-list-f2.md),
[tx-pgn-enable-list-f2.md](../../../../docs/DataFormats/Binary/bem-detail/tx-pgn-enable-list-f2.md).

The aggregated results (`RxPgnEnableListF2Result` / `TxPgnEnableListF2Result`
in `public/bem_responses/pgn_enable_list_f2.hpp`) carry the standard-variant
entry rows (keyed by the device-local `pgnIndex` from the Supported PGN
List) and, on firmware that emits it, the decoded proprietary bitmap pages
with an expanded list of enabled PGNs.

To *change* enable state, use the per-PGN `0x46`/`0x47` verbs above.

---

## List management commands

These mutate the list state without touching individual PGN entries.

### Delete PGN Enable Lists (`0x4A`)

Clear the lists, leaving only the PGNs the device must keep (`RemoteDevice`
only). The `selector` byte chooses which list(s):

| Selector | Effect |
| -------- | ------ |
| `0` | Delete Rx list only |
| `1` | Delete Tx list only |
| `2` | Delete both Rx and Tx lists |

```cpp
void deletePgnEnableLists(uint8_t selector, std::chrono::milliseconds timeout,
                          BemResultCallback callback);
```

Wire-protocol detail:
[delete-pgn-enable-lists.md](../../../../docs/DataFormats/Binary/bem-detail/delete-pgn-enable-lists.md).

### Activate PGN Enable Lists (`0x4B`)

Applies the changes made by the `set*` verbs and Delete on an NGT-1 or NGW-1
(firmware 2.x). Firmware 3.x applies each change as it is made, so there it
succeeds and does nothing. Wire-protocol detail:
[activate-pgn-enable-lists.md](../../../../docs/DataFormats/Binary/bem-detail/activate-pgn-enable-lists.md).

```cpp
void activatePgnEnableLists(std::chrono::milliseconds timeout,
                            BemResultCallback callback);
```

### Default PGN Enable List (`0x4C`)

Restores the operating-mode default Rx/Tx enable list(s), replacing whatever
was set. Useful for "reset to known good" flows. The
selector is the `DeletePgnListSelector` enum
(`public/bem_responses/pgn_enable_lists.hpp`): `RxList`, `TxList` or `Both`.
It applies at once; no activate is needed. An NGT-1 or NGW-1 restores both lists,
whatever the selector says. Wire-protocol detail:
[default-pgn-enable-list.md](../../../../docs/DataFormats/Binary/bem-detail/default-pgn-enable-list.md).

```cpp
void defaultPgnEnableList(DeletePgnListSelector selector,
                          std::chrono::milliseconds timeout,
                          BemResultCallback callback);
```

### Params PGN Enable Lists (`0x4D`)

Read-only query returning sizing/status info about the lists
(entry counts, capacity, sync state); `RemoteDevice` only. The response is a
`ParamsPgnEnableListsResponse`
(`public/bem_responses/params_pgn_enable_lists.hpp`):

- `rxListActiveCount` of `rxListMaxCapacity` entries are in use in the Rx list,
  and `txListActiveCount` of `txListMaxCapacity` in the Tx list. The device
  sends one count per list, so `rxListSessionCount` and `txListSessionCount`
  hold the same values: use `isSynced()` to find a change that is not yet
  applied.
- `rxRealCount` and `rxRealCapacity` are the "real" Rx PGNs of the wire page.
  Firmware 3.x always sends 0 for both.
- `isSynced()` is true when both lists are applied to the hardware. The device
  sends one flag for both lists, so `isRxSynced()` and `isTxSynced()` always
  agree with it.
- `isStoreSynced()` is true when the device reports the lists as saved to
  EEPROM.

Firmware 3.x always reports the lists as applied and saved, so the sync values
carry information only on an NGT-1 or NGW-1. The
[wire page](../../../../docs/DataFormats/Binary/bem-detail/params-pgn-enable-lists.md)
links the changes that firmware 3.x does not save.

Wire-protocol detail:
[params-pgn-enable-lists.md](../../../../docs/DataFormats/Binary/bem-detail/params-pgn-enable-lists.md).

```cpp
void getParamsPgnEnableLists(std::chrono::milliseconds timeout,
                             ParamsPgnEnableListsCallback callback);
```

---

## Typical configuration flow (local gateway)

```cpp
/* Each set applies at once and is saved by the device */
session->setRxPgnEnable(129025, /* enable */ 1, std::chrono::seconds(3), ack);
session->setTxPgnEnableWithRate(129025, 1, /* ms */ 100, std::chrono::seconds(3), ack);
```

(each `ack` is a `BemResultCallback`; chain the calls from inside the
previous callback if strict ordering matters — the SDK correlates one
in-flight request per command type.)

Nothing else is needed: the changes are still there after a power cycle. An
NGT-1 or NGW-1 (firmware 2.x) applies and saves them by itself about ten
seconds after the last set. To apply them straight away, add:

```cpp
session->activatePgnEnableLists(std::chrono::seconds(3), ack);
```
