#ifndef __ACTISENSE_SDK_BEM_PARAMS_PGN_ENABLE_LISTS_HPP
#define __ACTISENSE_SDK_BEM_PARAMS_PGN_ENABLE_LISTS_HPP

/**************************************************************************/ /**
 \file       params_pgn_enable_lists.hpp
 \author     (Created) Phil Whitehurst
 \date       (Created) 28/01/2026
 \brief      Params PGN Enable Lists BEM command types and helpers
 \details    Structures and functions for encoding/decoding Params PGN Enable
			 Lists (0x4D) BEM commands. This command retrieves the current
			 capacity and synchronization status of PGN enable lists.

 \copyright  <h2>&copy; COPYRIGHT 2026 Active Research Limited<br>ALL RIGHTS RESERVED</h2>
 *******************************************************************************/

/* Dependent includes ------------------------------------------------------- */
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "public/bem_responses/params_pgn_enable_lists.hpp"

namespace Actisense
{
	namespace Sdk
	{
		/* Constants ------------------------------------------------------------ */

		/// Params PGN Enable Lists request size (no data payload)
		static constexpr std::size_t kParamsPgnEnableListsRequestSize = 0;

		/// Params PGN Enable Lists response size (14 bytes)
		static constexpr std::size_t kParamsPgnEnableListsResponseSize = 14;

		/* Helper Functions ----------------------------------------------------- */

		/**************************************************************************/ /**
		 \brief      Decode Params PGN Enable Lists response from BEM data payload
		 \param[in]  data       BEM response data (after 12-byte header)
		 \param[out] response   Decoded response structure
		 \param[out] outError   Error message if decoding fails
		 \return     True on success, false on error
		 \details    Response format (14 bytes):
					 - Bytes 0-1:   Real Rx PGN count (uint16_t LE)
					 - Bytes 2-3:   Real Rx PGN capacity (uint16_t LE)
					 - Bytes 4-5:   Virtual Rx PGN count (uint16_t LE)
					 - Bytes 6-7:   Virtual Rx PGN capacity (uint16_t LE)
					 - Bytes 8-9:   Virtual Tx PGN count (uint16_t LE)
					 - Bytes 10-11: Virtual Tx PGN capacity (uint16_t LE)
					 - Byte 12:     Hardware sync status (1=synced, 0=pending)
					 - Byte 13:     EEPROM sync status (1=synced, 0=pending)
		 *******************************************************************************/
		[[nodiscard]] inline bool
		decodeParamsPgnEnableListsResponse(std::span<const uint8_t> data,
										   ParamsPgnEnableListsResponse& response,
										   std::string& outError) {
			if (data.size() < kParamsPgnEnableListsResponseSize) {
				outError = "Params PGN Enable Lists response too short: expected " +
						   std::to_string(kParamsPgnEnableListsResponseSize) + " bytes, got " +
						   std::to_string(data.size());
				return false;
			}

			const auto readU16 = [&data](std::size_t offset) {
				return static_cast<uint16_t>(data[offset] |
											 (static_cast<uint16_t>(data[offset + 1]) << 8));
			};

			/* Rx parameters */
			response.rxRealCount = readU16(0);
			response.rxRealCapacity = readU16(2);
			response.rxListSessionCount = readU16(4);
			response.rxListActiveCount = response.rxListSessionCount;
			response.rxListMaxCapacity = readU16(6);

			/* Tx parameters */
			response.txListSessionCount = readU16(8);
			response.txListActiveCount = response.txListSessionCount;
			response.txListMaxCapacity = readU16(10);

			/* On the wire 1 means synced; the response fields use 0 for synced */
			response.rxSyncStatus = (data[12] == 1) ? 0 : 1;
			response.txSyncStatus = response.rxSyncStatus;
			response.storeSyncStatus = (data[13] == 1) ? 0 : 1;

			return true;
		}

		/**************************************************************************/ /**
		 \brief      Encode Params PGN Enable Lists request data
		 \param[out] outData    Encoded request data (empty)
		 *******************************************************************************/
		inline void encodeParamsPgnEnableListsRequest(std::vector<uint8_t>& outData) {
			outData.clear();
			/* No payload for GET request */
		}

		/**************************************************************************/ /**
		 \brief      Format Params PGN Enable Lists response as human-readable string
		 \param[in]  response  Decoded response
		 \return     Formatted string representation
		 *******************************************************************************/
		[[nodiscard]] inline std::string
		formatParamsPgnEnableLists(const ParamsPgnEnableListsResponse& response) {
			std::string result;
			result.reserve(256);

			result += "PGN Enable Lists Parameters:\n";
			result += "  Rx List:\n";
			result += "    Max Capacity: " + std::to_string(response.rxListMaxCapacity) + "\n";
			result += "    In Use: " + std::to_string(response.rxListActiveCount) + "\n";
			result += "    Real Capacity: " + std::to_string(response.rxRealCapacity) + "\n";
			result += "    Real In Use: " + std::to_string(response.rxRealCount) + "\n";
			result += "  Tx List:\n";
			result += "    Max Capacity: " + std::to_string(response.txListMaxCapacity) + "\n";
			result += "    In Use: " + std::to_string(response.txListActiveCount) + "\n";
			result +=
				"  Hardware Sync: " + std::string(response.isSynced() ? "Synced" : "Pending") +
				"\n";
			result +=
				"  EEPROM Sync: " + std::string(response.isStoreSynced() ? "Synced" : "Pending") +
				"\n";

			return result;
		}

	} /* namespace Sdk */
} /* namespace Actisense */

#endif /* __ACTISENSE_SDK_BEM_PARAMS_PGN_ENABLE_LISTS_HPP */

/**************** (C) COPYRIGHT Active Research Limited  ** END OF FILE **/
