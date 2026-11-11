#ifndef __ACTISENSE_SDK_PUBLIC_BEM_RESPONSES_MODE_CHANGE
#define __ACTISENSE_SDK_PUBLIC_BEM_RESPONSES_MODE_CHANGE

/**************************************************************************/ /**
 \file       mode_change.hpp
 \author     (Created) Phil Whitehurst
 \date       (Created) 11/11/2026
 \brief      Public Mode Change unsolicited payload data structure
 \details    Decoded payload of the Mode Change (0xF5) unsolicited BEM
			 message, delivered as the payload of a typed ParsedMessageEvent
			 (messageType == "ModeChange"). A device sends it once an
			 operating-mode change has been applied: from then on it routes
			 and encodes data as the new mode does. The reply to a Set
			 Operating Mode command only says the change was accepted.
			 The wire-format decode helper lives in the internal
			 protocols/bem/bem_commands/mode_change.hpp.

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
		 \brief      Mode Change message data
		 \details    Decoded from the BEM F5H unsolicited message
		 *******************************************************************************/
		struct ModeChangeData
		{
			/// The operating mode now applied; compare with OperatingMode
			/// (public/operating_mode.hpp) by casting
			uint16_t operatingMode = 0;
			/// The baud rate of the link it arrived on; 0 for a link with
			/// none, such as a TCP data server
			uint32_t baudRate = 0;
		};

	} /* namespace Sdk */
} /* namespace Actisense */

#endif /* __ACTISENSE_SDK_PUBLIC_BEM_RESPONSES_MODE_CHANGE */

/**************** (C) COPYRIGHT Active Research Limited  ** END OF FILE **/
