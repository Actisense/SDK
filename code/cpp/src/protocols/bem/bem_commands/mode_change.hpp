#ifndef __ACTISENSE_SDK_BEM_MODE_CHANGE_HPP
#define __ACTISENSE_SDK_BEM_MODE_CHANGE_HPP

/**************************************************************************/ /**
 \file       mode_change.hpp
 \author     (Created) Phil Whitehurst
 \date       (Created) 11/11/2026
 \brief      Mode Change unsolicited message decoding
 \details    Decodes the Mode Change (0xF5) BEM unsolicited message, which a
			 device sends once an operating-mode change has been applied.
			 Payload: 6 bytes, uint16_t operating mode then uint32_t baud
			 rate, both little-endian.

 \copyright  <h2>&copy; COPYRIGHT 2026 Active Research Limited<br>ALL RIGHTS RESERVED</h2>
 *******************************************************************************/

/* Dependent includes ------------------------------------------------------- */
#include <cstdint>
#include <span>
#include <string>

#include "public/bem_responses/mode_change.hpp"

namespace Actisense
{
	namespace Sdk
	{
		/* Constants ------------------------------------------------------------ */

		/// Mode Change payload size (6 bytes)
		static constexpr std::size_t kModeChangeSize = 6;

		/* Helper Functions ----------------------------------------------------- */

		/**************************************************************************/ /**
		 \brief      Decode Mode Change from BEM data payload
		 \param[in]  data       BEM response data (after 12-byte header)
		 \param[out] change     Decoded message
		 \param[out] outError   Error message if decoding fails
		 \return     True on success, false if the payload is too short
		 \details    Extra trailing bytes are ignored, so a later firmware may
					 extend the payload.
		 *******************************************************************************/
		[[nodiscard]] inline bool decodeModeChange(std::span<const uint8_t> data,
												   ModeChangeData& change, std::string& outError) {
			if (data.size() < kModeChangeSize) {
				outError = "Mode Change data too short: expected " +
						   std::to_string(kModeChangeSize) + " bytes, got " +
						   std::to_string(data.size());
				return false;
			}
			change.operatingMode = static_cast<uint16_t>(static_cast<uint16_t>(data[0]) |
														 (static_cast<uint16_t>(data[1]) << 8));
			change.baudRate =
				static_cast<uint32_t>(data[2]) | (static_cast<uint32_t>(data[3]) << 8) |
				(static_cast<uint32_t>(data[4]) << 16) | (static_cast<uint32_t>(data[5]) << 24);
			return true;
		}

	} /* namespace Sdk */
} /* namespace Actisense */

#endif /* __ACTISENSE_SDK_BEM_MODE_CHANGE_HPP */

/**************** (C) COPYRIGHT Active Research Limited  ** END OF FILE **/
