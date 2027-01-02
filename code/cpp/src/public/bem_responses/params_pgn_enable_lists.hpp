#ifndef __ACTISENSE_SDK_PUBLIC_BEM_RESPONSES_PARAMS_PGN_ENABLE_LISTS
#define __ACTISENSE_SDK_PUBLIC_BEM_RESPONSES_PARAMS_PGN_ENABLE_LISTS

/**************************************************************************/ /**
 \file       params_pgn_enable_lists.hpp
 \author     (Created) Phil Whitehurst
 \date       (Created) 15/06/2026
 \brief      Public Params PGN Enable Lists response data structure
 \details    Decoded payload of the Params PGN Enable Lists (0x4D) BEM command,
			 surfaced through ParamsPgnEnableListsCallback. The wire-format
			 constants and decode/encode/format helpers live in the internal
			 protocols/bem/bem_commands/params_pgn_enable_lists.hpp.

 \copyright  <h2>&copy; COPYRIGHT 2026 Active Research Limited<br>ALL RIGHTS RESERVED</h2>
 *******************************************************************************/

/* Dependent includes ------------------------------------------------------- */
#include <cstdint>

namespace Actisense
{
	namespace Sdk
	{
		/* Data Structures ------------------------------------------------------ */

		/**************************************************************************/ /**
		 \brief      Params PGN Enable Lists response structure
		 \details    Entries in use, capacity and synchronization status of the PGN
					 enable lists. The device reports one count per list, so the
					 session and active counts of a list are always equal: use
					 isSynced() to find a change that is not yet applied. It reports
					 one hardware sync flag for both lists, so the Rx and Tx sync
					 values are always equal too.
		 \note       Firmware 3.x always reports the lists as applied and saved. The
					 sync values carry information only on an NGT-1 or NGW-1.
		 *******************************************************************************/
		struct ParamsPgnEnableListsResponse
		{
			/* Rx PGN Enable List parameters */
			uint16_t rxListMaxCapacity = 0;	 ///< Maximum Rx list entries
			uint16_t rxListSessionCount = 0; ///< Same value as rxListActiveCount
			uint16_t rxListActiveCount = 0;	 ///< Rx list entries in use

			/* Tx PGN Enable List parameters */
			uint16_t txListMaxCapacity = 0;	 ///< Maximum Tx list entries
			uint16_t txListSessionCount = 0; ///< Same value as txListActiveCount
			uint16_t txListActiveCount = 0;	 ///< Tx list entries in use

			/* Sync status flags: both hold the one hardware flag */
			uint8_t rxSyncStatus = 0; ///< Rx list sync status (0=synced, 1=pending)
			uint8_t txSyncStatus = 0; ///< Tx list sync status (0=synced, 1=pending)

			/* "Real" Rx PGNs, counted apart from the Rx list above */
			uint16_t rxRealCount = 0;	 ///< Real Rx PGNs in use (0 on firmware 3.x)
			uint16_t rxRealCapacity = 0; ///< Maximum real Rx PGNs (0 on firmware 3.x)

			/* Sync with the EEPROM, one flag for both lists */
			uint8_t storeSyncStatus = 0; ///< EEPROM sync status (0=synced, 1=pending)

			/// Check if Rx list is in sync with hardware
			[[nodiscard]] bool isRxSynced() const noexcept { return rxSyncStatus == 0; }

			/// Check if Tx list is in sync with hardware
			[[nodiscard]] bool isTxSynced() const noexcept { return txSyncStatus == 0; }

			/// Check if both lists are in sync with hardware
			[[nodiscard]] bool isSynced() const noexcept { return isRxSynced() && isTxSynced(); }

			/// Check if the device reports the lists as saved to EEPROM
			[[nodiscard]] bool isStoreSynced() const noexcept { return storeSyncStatus == 0; }
		};

	} /* namespace Sdk */
} /* namespace Actisense */

#endif /* __ACTISENSE_SDK_PUBLIC_BEM_RESPONSES_PARAMS_PGN_ENABLE_LISTS */

/**************** (C) COPYRIGHT Active Research Limited  ** END OF FILE **/
