# Delete PGN Enable Lists

Deletes the Rx PGN Enable List, the Tx PGN Enable List or both, allowing you to rebuild from scratch. Except on an NGT-1 or NGW-1, the PGNs the device must keep stay enabled.

When the deletion applies and is saved depends on the firmware:

- **3.150 and later**: it applies at once and the device saves it.
- **3.x before 3.150, and PRO-MUX, PRO-BUF and PRO-NDC-1-E2K 2.x releases up to 2.569**: it applies at once but is not saved on its own, so a restart brings the previous list back unless a later [Rx PGN Enable](rx-pgn-enable.md) or [Tx PGN Enable](tx-pgn-enable.md) Set saved the list.
- **NGT-1 and NGW-1 (2.x)**: it applies on [Activate PGN Enable Lists](activate-pgn-enable-lists.md) and is saved by [Commit To EEPROM](commit-to-eeprom.md). The device also does both by itself about ten seconds after the last change.

## Command Ids

| Type | BST ID | BEM Id |
| -------- | ------- | ------- |
| Command | A1H | 4AH |
| Response | A0H | 4AH |

## BEM Data Block details

### Request (Delete list)

This command requires a parameter specifying which list to delete:

| Offset  | Description              | Size           |
| ------- | ------------------------ | ---------------|
| 0       | List ID                  | 1 byte (uint8_t) |

**List ID** (PGNEnableList_t enumeration):
- 0x00: Rx List - Delete Rx PGN Enable List only
- 0x01: Tx List - Delete Tx PGN Enable List only
- 0x02: RxTx List - Delete both Rx and Tx PGN Enable Lists

### Response Data Block

The response echoes the List ID to confirm which list was deleted:

| Offset  | Description              | Size           |
| ------- | ------------------------ | ---------------|
| 0       | List ID                  | 1 byte (uint8_t) |

Same values as request.

### Example - Delete Rx PGN Enable List Request

Delete only the Rx PGN Enable List:

| Offset | Field | Value | Description |
| -------- | ------- | ------- | ------------- |
| 0 | BST ID | A1H | Delete PGN Enable Lists BEM command |
| 1 | BST Length | 02H | 2 bytes (1 BEM ID + 1 data) |
| 2 | BEM Id | 4AH | Delete PGN Enable Lists identifier |
| 3 | List ID | 00H | Rx List (0x00) |

### Example - Delete Rx PGN Enable List Response

Response confirming Rx list deletion:

| Offset | Field | Value | Description |
|--------|-------|-------|-------------|
| 0 | BST ID | A0H | BEM response message |
| 1 | BST Length | 0DH | 13 bytes total (1 + 11 + 1) |
| 2 | BEM Id | 4AH | Delete PGN Enable Lists identifier |
| **3-13** | **BEM Header** | ... | **11-byte standard BEM response header** |
| 3-6 | SequenceID | 00 00 00 00 | No sequence |
| 7-10 | ModelID | 01 00 00 00 | Device Model ID |
| 11-14 | SerialID | 39 30 00 00 | Device Serial ID |
| 15-18 | Error Code | 00 00 00 00 | ES_NoError = 0 (success) |
| **19** | **Data Block** | ... | **1 byte: list ID** |
| 19 | List ID | 00H | Rx List confirmed deleted |

### Example - Delete Both Lists Request

Delete both Rx and Tx PGN Enable Lists:

| Offset | Field | Value | Description |
| -------- | ------- | ------- | ------------- |
| 0 | BST ID | A1H | Delete PGN Enable Lists BEM command |
| 1 | BST Length | 02H | 2 bytes |
| 2 | BEM Id | 4AH | Delete PGN Enable Lists identifier |
| 3 | List ID | 02H | RxTx List (0x02) - delete both |

### Example - Delete Both Lists Response

Response confirming both lists deleted:

| Offset | Field | Value | Description |
|--------|-------|-------|-------------|
| 0 | BST ID | A0H | BEM response message |
| 1 | BST Length | 0DH | 13 bytes total |
| 2 | BEM Id | 4AH | Delete PGN Enable Lists identifier |
| 3-13 | BEM Header | ... | Standard response header |
| 14 | List ID | 02H | RxTx List confirmed deleted |

## Notes

- **Other cases not saved**:
  - On a device in a mode that receives every PGN, the Rx list is full again after a restart, because the mode receives every PGN each time it starts. NGT Transfer Rx All is such a mode; on some gateways so are the W2K Normal, User and CAN-packet modes
  - An EMU-1 saves no PGN Enable List change, and from firmware 3.150 refuses this command

- **Workflow for Rebuilding Lists**:
  1. **Delete** existing list using this command
  2. **Add** individual PGNs using [Rx PGN Enable](rx-pgn-enable.md) or [Tx PGN Enable](tx-pgn-enable.md)
  3. On an NGT-1 or NGW-1 only, **Activate** the new list and **persist** it with [Commit To EEPROM](commit-to-eeprom.md)

- **Effect on Traffic**: Other devices apply the deletion to CAN traffic at once. On an NGT-1 or NGW-1:
  - The hardware continues using previous settings until [Activate](activate-pgn-enable-lists.md) is called, or until the device applies the change itself about ten seconds after the last one
  - This allows building a complete new list before activating

- **List ID Values**:
  | Value | Name | Description |
  |-------|------|-------------|
  | 0x00 | Rx | Receive PGN Enable List |
  | 0x01 | Tx | Transmit PGN Enable List |
  | 0x02 | RxTx | Both Rx and Tx lists |

- **List After Delete**: Except on an NGT-1 or NGW-1, after deletion:
  - [Rx PGN Enable List F2](rx-pgn-enable-list-f2.md) returns only the PGNs the device must keep
  - [Params PGN Enable Lists](params-pgn-enable-lists.md) counts only those
  - List is ready to receive new PGN additions

- **Common Error Responses**:
  - **ES11_COMMAND_DATA_OUT_OF_RANGE (-1159)**: Invalid List ID value
  - **ES_NoError (0)**: Deletion successful (even if list was already empty)

- **Atomic Operation**: Deleting RxTx (0x02) is atomic:
  - Both lists are deleted together
  - If one fails, neither is deleted
  - Equivalent to calling delete twice but more efficient

- **Re-Activation (NGT-1 and NGW-1)**: After delete and rebuild:
  - Call [Activate PGN Enable Lists](activate-pgn-enable-lists.md)
  - The hardware uses the new settings once activated
  - Activation causes brief pause in CAN traffic

- **Typical Use Cases**:
  1. **Factory Reset**: Delete all, restore defaults
  2. **Reconfiguration**: Delete, add new PGNs
  3. **Troubleshooting**: Delete list to disable all filtering temporarily

- **See Also**:
  - [Activate PGN Enable Lists](activate-pgn-enable-lists.md) - Apply changes on NGT-1 and NGW-1 (0x4B)
  - [Default PGN Enable List](default-pgn-enable-list.md) - Restore factory defaults (0x4C)
  - [Rx PGN Enable](rx-pgn-enable.md) - Add individual Rx PGNs (0x46)
  - [Tx PGN Enable](tx-pgn-enable.md) - Add individual Tx PGNs (0x47)
  - [Commit To EEPROM](commit-to-eeprom.md) - Make changes persistent on NGT-1 and NGW-1 (0x01)
  - [Params PGN Enable Lists](params-pgn-enable-lists.md) - Check list status (0x4D)