/**************************************************************************//**
\file       test_pgn_list_management.cpp
\brief      Unit tests for PGN List Management BEM commands
\details    Tests encode/decode for Supported PGN List (0x40), Delete PGN
            Enable Lists (0x4A), Activate PGN Enable Lists (0x4B), Default
            PGN Enable List (0x4C), Params PGN Enable Lists (0x4D), and PGN
            Enable List F2 (0x4E-0x4F)

\copyright  <h2>&copy; COPYRIGHT 2026 Active Research Limited<br>ALL RIGHTS RESERVED</h2>
*******************************************************************************/

/* Dependent includes ------------------------------------------------------- */
#include "protocols/bem/bem_commands/supported_pgn_list.hpp"
#include "protocols/bem/bem_commands/delete_pgn_enable_lists.hpp"
#include "protocols/bem/bem_commands/activate_pgn_enable_lists.hpp"
#include "protocols/bem/bem_commands/default_pgn_enable_list.hpp"
#include "protocols/bem/bem_commands/params_pgn_enable_lists.hpp"
#include "protocols/bem/bem_commands/rx_pgn_enable_list_f2.hpp"
#include "protocols/bem/bem_commands/tx_pgn_enable_list_f2.hpp"
#include "protocols/bem/bem_commands/bem_commands.hpp"
#include "protocols/bem/bem_protocol.hpp"

#include <gtest/gtest.h>
#include <array>
#include <chrono>
#include <thread>
#include <vector>

namespace Actisense
{
namespace Sdk
{
namespace Test
{

/* Test Fixture ------------------------------------------------------------- */

class PgnListManagementTest : public ::testing::Test
{
protected:
	BemProtocol m_protocol;
	std::vector<uint8_t> m_frame;
	std::string m_error;

	void SetUp() override
	{
		m_frame.clear();
		m_error.clear();
	}

	/* Helper to find BEM ID in frame */
	bool findBemIdInFrame(uint8_t bemId) const
	{
		for (std::size_t i = 4; i < m_frame.size() - 3; ++i) {
			if (m_frame[i] == bemId) {
				return true;
			}
		}
		return false;
	}
};

/* Supported PGN List (0x40) Tests ------------------------------------------ */

TEST_F(PgnListManagementTest, SupportedPgnList_EncodeGetRequest)
{
	EXPECT_TRUE(m_protocol.buildGetSupportedPgnList(0, 1, m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());

	EXPECT_TRUE(findBemIdInFrame(0x40)) << "BEM ID 0x40 not found in frame";
}

TEST_F(PgnListManagementTest, SupportedPgnList_DecodeResponse)
{
	/* Wire format (post-BEM-header): xid + SVID + dbVer + total + firstIdx +
	   subCount + (pgnIndex u8, pgn u24 LE) × subCount.
	   This sample: xid=01, SVID=0x1100, dbVer=2100, total=10, firstIdx=0,
	   subCount=3, entries (0,0x01EF60)(1,0x01F010)(2,0x01F114). */
	const std::vector<uint8_t> data = {
		0x01,                    /* transferId */
		0x00, 0x11, 0x00, 0x00,  /* SVID LE = 0x00001100 */
		0x34, 0x08,              /* dbVer LE = 2100 */
		0x0A,                    /* totalListSize */
		0x00,                    /* firstSubIdx */
		0x03,                    /* subCount */
		0x00, 0x60, 0xEF, 0x01,  /* idx 0 -> PGN 0x01EF60 */
		0x01, 0x10, 0xF0, 0x01,  /* idx 1 -> PGN 0x01F010 */
		0x02, 0x14, 0xF1, 0x01,  /* idx 2 -> PGN 0x01F114 */
	};

	SupportedPgnListResponse response;
	EXPECT_TRUE(decodeSupportedPgnListResponse(data, response, m_error));
	EXPECT_TRUE(m_error.empty());

	EXPECT_EQ(response.transferId, 1u);
	EXPECT_EQ(response.structureVariantId, kSupportedPgnListSvId);
	EXPECT_EQ(response.nmea2000DbVersion, 2100u);
	EXPECT_EQ(response.totalListSize, 10u);
	EXPECT_EQ(response.firstSubIdx, 0u);
	EXPECT_EQ(response.subCount, 3u);
	ASSERT_EQ(response.entries.size(), 3u);
	EXPECT_EQ(response.entries[0].pgnIndex, 0u);
	EXPECT_EQ(response.entries[0].pgn, 0x01EF60u);
	EXPECT_EQ(response.entries[1].pgnIndex, 1u);
	EXPECT_EQ(response.entries[1].pgn, 0x01F010u);
	EXPECT_EQ(response.entries[2].pgnIndex, 2u);
	EXPECT_EQ(response.entries[2].pgn, 0x01F114u);
}

TEST_F(PgnListManagementTest, SupportedPgnList_HasMore)
{
	SupportedPgnListResponse r;
	r.totalListSize = 10;
	r.firstSubIdx = 0;
	r.subCount = 3;
	EXPECT_TRUE(supportedPgnListHasMore(r));

	r.firstSubIdx = 7;
	r.subCount = 3; /* consumed 10 -> equal to total, no more */
	EXPECT_FALSE(supportedPgnListHasMore(r));
}

TEST_F(PgnListManagementTest, SupportedPgnList_DecodeRejectsWrongSvId)
{
	std::vector<uint8_t> data = {
		0x01, 0xFF, 0xFF, 0xFF, 0xFF, /* xid + bad SVID */
		0x00, 0x00, 0x00, 0x00, 0x00,
	};
	SupportedPgnListResponse response;
	EXPECT_FALSE(decodeSupportedPgnListResponse(data, response, m_error));
	EXPECT_NE(m_error.find("Structure Variant"), std::string::npos);
}

TEST_F(PgnListManagementTest, SupportedPgnList_DecodeTooShort)
{
	const std::vector<uint8_t> shortData = {0x00, 0x01};

	SupportedPgnListResponse response;
	EXPECT_FALSE(decodeSupportedPgnListResponse(shortData, response, m_error));
	EXPECT_FALSE(m_error.empty());
}

TEST_F(PgnListManagementTest, SupportedPgnList_DecodeRejectsTruncatedEntries)
{
	std::vector<uint8_t> data = {
		0x01, 0x00, 0x11, 0x00, 0x00, /* xid + SVID */
		0x34, 0x08, 0x0A, 0x00, 0x03, /* dbVer + total=10 + firstIdx=0 + subCount=3 */
		0x00, 0x60, 0xEF, 0x01,       /* only one entry */
	};
	SupportedPgnListResponse response;
	EXPECT_FALSE(decodeSupportedPgnListResponse(data, response, m_error));
	EXPECT_NE(m_error.find("truncated"), std::string::npos);
}

TEST_F(PgnListManagementTest, SupportedPgnList_Constants)
{
	EXPECT_EQ(kSupportedPgnListGetRequestSize, 2u);
	EXPECT_EQ(kSupportedPgnListResponseHeaderSize, 10u);
	EXPECT_EQ(kSupportedPgnListEntrySize, 4u);
	EXPECT_EQ(kSupportedPgnListSvId, 0x00001100u);
	EXPECT_EQ(kSupportedPgnListMaxPgnsPerMessage, 48u);
}

/* Delete PGN Enable Lists (0x4A) Tests ------------------------------------- */

TEST_F(PgnListManagementTest, DeletePgnEnableLists_EncodeRequestRx)
{
	std::vector<uint8_t> data;
	encodeDeletePgnEnableListsRequest(DeletePgnListSelector::RxList, data);

	EXPECT_EQ(data.size(), kDeletePgnEnableListsRequestSize);
	EXPECT_EQ(data[0], 0x00);
}

TEST_F(PgnListManagementTest, DeletePgnEnableLists_EncodeRequestTx)
{
	std::vector<uint8_t> data;
	encodeDeletePgnEnableListsRequest(DeletePgnListSelector::TxList, data);

	EXPECT_EQ(data.size(), kDeletePgnEnableListsRequestSize);
	EXPECT_EQ(data[0], 0x01);
}

TEST_F(PgnListManagementTest, DeletePgnEnableLists_EncodeRequestBoth)
{
	std::vector<uint8_t> data;
	encodeDeletePgnEnableListsRequest(DeletePgnListSelector::Both, data);

	EXPECT_EQ(data.size(), kDeletePgnEnableListsRequestSize);
	EXPECT_EQ(data[0], 0x02);
}

TEST_F(PgnListManagementTest, DeletePgnEnableLists_BuilderValid)
{
	EXPECT_TRUE(m_protocol.buildDeletePgnEnableLists(0x00, m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());
}

TEST_F(PgnListManagementTest, DeletePgnEnableLists_BuilderInvalid)
{
	EXPECT_FALSE(m_protocol.buildDeletePgnEnableLists(0x03, m_frame, m_error));
	EXPECT_FALSE(m_error.empty());
}

TEST_F(PgnListManagementTest, DeletePgnEnableLists_SelectorToString)
{
	EXPECT_STREQ(deletePgnListSelectorToString(DeletePgnListSelector::RxList), "Rx List");
	EXPECT_STREQ(deletePgnListSelectorToString(DeletePgnListSelector::TxList), "Tx List");
	EXPECT_STREQ(deletePgnListSelectorToString(DeletePgnListSelector::Both), "Both Lists");
}

/* Activate PGN Enable Lists (0x4B) Tests ----------------------------------- */

TEST_F(PgnListManagementTest, ActivatePgnEnableLists_EncodeRequest)
{
	std::vector<uint8_t> data;
	encodeActivatePgnEnableListsRequest(data);

	EXPECT_EQ(data.size(), kActivatePgnEnableListsRequestSize);
	EXPECT_TRUE(data.empty());
}

TEST_F(PgnListManagementTest, ActivatePgnEnableLists_Builder)
{
	EXPECT_TRUE(m_protocol.buildActivatePgnEnableLists(m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());
}

/* Default PGN Enable List (0x4C) Tests ------------------------------------- */

TEST_F(PgnListManagementTest, DefaultPgnEnableList_EncodeRequestRx)
{
	std::vector<uint8_t> data;
	encodeDefaultPgnEnableListRequest(DeletePgnListSelector::RxList, data);

	ASSERT_EQ(data.size(), kDefaultPgnEnableListRequestSize);
	EXPECT_EQ(data[0], 0x00);
}

TEST_F(PgnListManagementTest, DefaultPgnEnableList_EncodeRequestTx)
{
	std::vector<uint8_t> data;
	encodeDefaultPgnEnableListRequest(DeletePgnListSelector::TxList, data);

	ASSERT_EQ(data.size(), kDefaultPgnEnableListRequestSize);
	EXPECT_EQ(data[0], 0x01);
}

TEST_F(PgnListManagementTest, DefaultPgnEnableList_Builder)
{
	EXPECT_TRUE(m_protocol.buildDefaultPgnEnableList(DeletePgnListSelector::Both, m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());
}

/* Params PGN Enable Lists (0x4D) Tests ------------------------------------- */

TEST_F(PgnListManagementTest, ParamsPgnEnableLists_EncodeRequest)
{
	std::vector<uint8_t> data;
	encodeParamsPgnEnableListsRequest(data);

	EXPECT_EQ(data.size(), kParamsPgnEnableListsRequestSize);
	EXPECT_TRUE(data.empty());
}

TEST_F(PgnListManagementTest, ParamsPgnEnableLists_Builder)
{
	EXPECT_TRUE(m_protocol.buildGetParamsPgnEnableLists(m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());
}

/* Data block captured from an NGT-1 (firmware 2.x). The non-zero counts and
   capacities all differ. */
TEST_F(PgnListManagementTest, ParamsPgnEnableLists_DecodeCapturedNgt1)
{
	const std::array<uint8_t, 14> data = {
		0x00, 0x00,   /* Real Rx count = 0 */
		0x00, 0x00,   /* Real Rx capacity = 0 */
		0x07, 0x00,   /* Virtual Rx count = 7 */
		0xA3, 0x00,   /* Virtual Rx capacity = 163 */
		0x0D, 0x00,   /* Virtual Tx count = 13 */
		0x96, 0x00,   /* Virtual Tx capacity = 150 */
		0x01,         /* Hardware sync status = YES */
		0x01          /* EEPROM sync status = YES */
	};

	ParamsPgnEnableListsResponse response;
	ASSERT_TRUE(decodeParamsPgnEnableListsResponse(data, response, m_error));
	EXPECT_TRUE(m_error.empty());

	EXPECT_EQ(response.rxListMaxCapacity, 163u);
	EXPECT_EQ(response.rxListSessionCount, 7u);
	EXPECT_EQ(response.rxListActiveCount, 7u);
	EXPECT_EQ(response.txListMaxCapacity, 150u);
	EXPECT_EQ(response.txListSessionCount, 13u);
	EXPECT_EQ(response.txListActiveCount, 13u);
	EXPECT_TRUE(response.isRxSynced());
	EXPECT_TRUE(response.isTxSynced());
	EXPECT_TRUE(response.isSynced());
	EXPECT_EQ(response.rxRealCount, 0u);
	EXPECT_EQ(response.rxRealCapacity, 0u);
	EXPECT_TRUE(response.isStoreSynced());
}

/* Data block captured from a gateway running firmware 3.x. */
TEST_F(PgnListManagementTest, ParamsPgnEnableLists_DecodeCapturedFirmware3)
{
	const std::array<uint8_t, 14> data = {0x00, 0x00, 0x00, 0x00, 0x39, 0x00, 0xC8,
										  0x00, 0x38, 0x00, 0xC8, 0x00, 0x01, 0x01};

	ParamsPgnEnableListsResponse response;
	ASSERT_TRUE(decodeParamsPgnEnableListsResponse(data, response, m_error));

	EXPECT_EQ(response.rxListMaxCapacity, 200u);
	EXPECT_EQ(response.rxListActiveCount, 57u);
	EXPECT_EQ(response.txListMaxCapacity, 200u);
	EXPECT_EQ(response.txListActiveCount, 56u);
	EXPECT_TRUE(response.isSynced());
	EXPECT_TRUE(response.isStoreSynced());
}

/* Constructed from the wire format: distinct bytes at every offset, including
   the high bytes, which are zero in every captured reply. */
TEST_F(PgnListManagementTest, ParamsPgnEnableLists_DecodeEveryOffset)
{
	const std::array<uint8_t, 14> data = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
										  0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x01, 0x00};

	ParamsPgnEnableListsResponse response;
	ASSERT_TRUE(decodeParamsPgnEnableListsResponse(data, response, m_error));

	EXPECT_EQ(response.rxRealCount, 0x0201u);
	EXPECT_EQ(response.rxRealCapacity, 0x0403u);
	EXPECT_EQ(response.rxListSessionCount, 0x0605u);
	EXPECT_EQ(response.rxListActiveCount, 0x0605u);
	EXPECT_EQ(response.rxListMaxCapacity, 0x0807u);
	EXPECT_EQ(response.txListSessionCount, 0x0A09u);
	EXPECT_EQ(response.txListActiveCount, 0x0A09u);
	EXPECT_EQ(response.txListMaxCapacity, 0x0C0Bu);
	EXPECT_TRUE(response.isSynced());
	EXPECT_FALSE(response.isStoreSynced());
}

/* Constructed from the wire format: all four combinations of the two flags. */
TEST_F(PgnListManagementTest, ParamsPgnEnableLists_SyncFlags)
{
	for (const bool hardware : {false, true}) {
		for (const bool store : {false, true}) {
			std::array<uint8_t, 14> data = {};
			data[12] = hardware ? 0x01 : 0x00;
			data[13] = store ? 0x01 : 0x00;

			ParamsPgnEnableListsResponse response;
			ASSERT_TRUE(decodeParamsPgnEnableListsResponse(data, response, m_error));

			EXPECT_EQ(response.isStoreSynced(), store);
			/* The device reports one hardware flag for both lists */
			EXPECT_EQ(response.isRxSynced(), hardware);
			EXPECT_EQ(response.isTxSynced(), hardware);
			EXPECT_EQ(response.isSynced(), hardware);
			EXPECT_EQ(response.rxSyncStatus, hardware ? 0u : 1u);
			EXPECT_EQ(response.txSyncStatus, hardware ? 0u : 1u);
			EXPECT_EQ(response.storeSyncStatus, store ? 0u : 1u);
		}
	}
}

TEST_F(PgnListManagementTest, ParamsPgnEnableLists_DecodeTooShort)
{
	const std::array<uint8_t, 10> shortData = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

	ParamsPgnEnableListsResponse response;
	EXPECT_FALSE(decodeParamsPgnEnableListsResponse(shortData, response, m_error));
	EXPECT_FALSE(m_error.empty());
}

TEST_F(PgnListManagementTest, ParamsPgnEnableLists_FormatOutput)
{
	ParamsPgnEnableListsResponse response;
	response.rxListMaxCapacity = 256;
	response.rxListActiveCount = 10;
	response.txListMaxCapacity = 768;
	response.txListActiveCount = 20;
	response.storeSyncStatus = 1;

	const std::string result = formatParamsPgnEnableLists(response);
	EXPECT_TRUE(result.find("Max Capacity: 256") != std::string::npos);
	EXPECT_TRUE(result.find("In Use: 10") != std::string::npos);
	EXPECT_TRUE(result.find("Max Capacity: 768") != std::string::npos);
	EXPECT_TRUE(result.find("In Use: 20") != std::string::npos);
	EXPECT_TRUE(result.find("Hardware Sync: Synced") != std::string::npos);
	EXPECT_TRUE(result.find("EEPROM Sync: Pending") != std::string::npos);
}

/* Rx PGN Enable List F2 (0x4E) Tests --------------------------------------- */

TEST_F(PgnListManagementTest, RxPgnEnableListF2_EncodeGetRequest)
{
	std::vector<uint8_t> data;
	encodeRxPgnEnableListF2GetRequest(data);
	EXPECT_TRUE(data.empty());
}

/* Note: 0x4E has no firmware SET handler; use the per-PGN 0x46 command. */

TEST_F(PgnListManagementTest, RxPgnEnableListF2_DecodeResponse)
{
	/* xid=01, SVID=0x1101, total=9, firstIdx=0, subCount=3, three entries */
	const std::vector<uint8_t> data = {
		0x01,
		0x01, 0x11, 0x00, 0x00,
		0x09, 0x00, 0x03,
		0x05, 0x00,
		0x08, 0x01,
		0x0B, 0x00,
	};

	RxPgnEnableListF2Response response;
	EXPECT_TRUE(decodeRxPgnEnableListF2Response(data, response, m_error));
	EXPECT_EQ(response.transferId, 1u);
	EXPECT_EQ(response.structureVariantId, kRxPgnEnableListF2SvId);
	EXPECT_EQ(response.totalListSize, 9u);
	EXPECT_EQ(response.firstSubIdx, 0u);
	EXPECT_EQ(response.subCount, 3u);
	ASSERT_EQ(response.entries.size(), 3u);
	EXPECT_EQ(response.entries[0].pgnIndex, 0x05u);
	EXPECT_EQ(response.entries[0].rxMask, 0x00u);
	EXPECT_EQ(response.entries[1].pgnIndex, 0x08u);
	EXPECT_EQ(response.entries[1].rxMask, 0x01u);
}

TEST_F(PgnListManagementTest, RxPgnEnableListF2_DecodeRejectsWrongSvId)
{
	std::vector<uint8_t> data = {0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0};
	RxPgnEnableListF2Response response;
	EXPECT_FALSE(decodeRxPgnEnableListF2Response(data, response, m_error));
	EXPECT_NE(m_error.find("Structure Variant"), std::string::npos);
}

TEST_F(PgnListManagementTest, RxPgnEnableListF2_Builder)
{
	EXPECT_TRUE(m_protocol.buildGetRxPgnEnableListF2(m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());
}

/* Tx PGN Enable List F2 (0x4F) Tests --------------------------------------- */

TEST_F(PgnListManagementTest, TxPgnEnableListF2_EncodeGetRequest)
{
	std::vector<uint8_t> data;
	encodeTxPgnEnableListF2GetRequest(data);
	EXPECT_TRUE(data.empty());
}

TEST_F(PgnListManagementTest, TxPgnEnableListF2_DecodeStdResponse)
{
	/* xid=01, SVID=0x1102, total=2, firstIdx=0, subCount=2, two entries */
	const std::vector<uint8_t> data = {
		0x01,
		0x02, 0x11, 0x00, 0x00,
		0x02, 0x00, 0x02,
		0x03, 0x06, 0xE8, 0x03,  /* idx 3, prio 6, rate 1000ms */
		0x04, 0x07, 0xFF, 0xFF,  /* idx 4, prio 7, rate disabled */
	};

	TxPgnEnableListF2Response response;
	EXPECT_TRUE(decodeTxPgnEnableListF2Response(data, response, m_error));
	EXPECT_EQ(response.variant, TxPgnEnableListF2Variant::Standard);
	EXPECT_EQ(response.transferId, 1u);
	EXPECT_EQ(response.structureVariantId, kTxPgnEnableListF2StdSvId);
	EXPECT_EQ(response.stdTotalListSize, 2u);
	EXPECT_EQ(response.stdFirstSubIdx, 0u);
	EXPECT_EQ(response.stdSubCount, 2u);
	ASSERT_EQ(response.stdEntries.size(), 2u);
	EXPECT_EQ(response.stdEntries[0].pgnIndex, 0x03u);
	EXPECT_EQ(response.stdEntries[0].priority, 6u);
	EXPECT_EQ(response.stdEntries[0].rateMs, 1000u);
	EXPECT_EQ(response.stdEntries[1].rateMs, kTxPgnRateDisabled);
}

TEST_F(PgnListManagementTest, TxPgnEnableListF2_DecodeProprietaryResponse)
{
	/* xid=02, SVID=0x1103, dp0Size=2, dp0=[01,00], dp1Size=1, dp1=[20] */
	const std::vector<uint8_t> data = {
		0x02,
		0x03, 0x11, 0x00, 0x00,
		0x02, 0x01, 0x00,
		0x01, 0x20,
	};

	TxPgnEnableListF2Response response;
	EXPECT_TRUE(decodeTxPgnEnableListF2Response(data, response, m_error));
	EXPECT_EQ(response.variant, TxPgnEnableListF2Variant::Proprietary);
	ASSERT_EQ(response.propDp0Bitmap.size(), 2u);
	EXPECT_EQ(response.propDp0Bitmap[0], 0x01u);
	EXPECT_EQ(response.propDp0Bitmap[1], 0x00u);
	ASSERT_EQ(response.propDp1Bitmap.size(), 1u);
	EXPECT_EQ(response.propDp1Bitmap[0], 0x20u);
}

TEST_F(PgnListManagementTest, TxPgnEnableListF2_DecodeRejectsUnknownSvId)
{
	std::vector<uint8_t> data = {0x01, 0xFF, 0xFF, 0xFF, 0xFF};
	TxPgnEnableListF2Response response;
	EXPECT_FALSE(decodeTxPgnEnableListF2Response(data, response, m_error));
}

/* Note: 0x4F has no firmware SET handler; use the per-PGN 0x47 command. */

TEST_F(PgnListManagementTest, TxPgnEnableListF2_Builder)
{
	EXPECT_TRUE(m_protocol.buildGetTxPgnEnableListF2(m_frame, m_error));
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(m_frame.empty());
}

/* Constants Tests ---------------------------------------------------------- */

TEST_F(PgnListManagementTest, Constants)
{
	EXPECT_EQ(kDeletePgnEnableListsRequestSize, 1u);
	EXPECT_EQ(kActivatePgnEnableListsRequestSize, 0u);
	EXPECT_EQ(kDefaultPgnEnableListRequestSize, 1u);
	EXPECT_EQ(kParamsPgnEnableListsResponseSize, 14u);
	EXPECT_EQ(kRxPgnEnableListF2MaxEntriesPerSubList, 96u);
	EXPECT_EQ(kTxPgnEnableListF2StdMaxEntriesPerSubList, 48u);
}

/* BEM Command ID String Tests ---------------------------------------------- */

TEST_F(PgnListManagementTest, BemCommandIdToString)
{
	EXPECT_EQ(bemCommandIdToString(BemCommandId::GetSupportedPgnList), "GetSupportedPgnList");
	EXPECT_EQ(bemCommandIdToString(BemCommandId::DeletePgnEnableLists), "DeletePgnEnableLists");
	EXPECT_EQ(bemCommandIdToString(BemCommandId::ActivatePgnEnableLists), "ActivatePgnEnableLists");
	EXPECT_EQ(bemCommandIdToString(BemCommandId::DefaultPgnEnableList), "DefaultPgnEnableList");
	EXPECT_EQ(bemCommandIdToString(BemCommandId::ParamsPgnEnableLists), "ParamsPgnEnableLists");
	EXPECT_EQ(bemCommandIdToString(BemCommandId::GetSetRxPgnEnableListF2), "GetSetRxPgnEnableListF2");
	EXPECT_EQ(bemCommandIdToString(BemCommandId::GetSetTxPgnEnableListF2), "GetSetTxPgnEnableListF2");
}

/* Accumulator helpers ------------------------------------------------------ */

namespace
{
	RxPgnEnableListF2Response makeRxSubList(uint8_t xid, uint8_t total, uint8_t first,
											std::vector<RxPgnEnableEntry> entries)
	{
		RxPgnEnableListF2Response msg;
		msg.transferId = xid;
		msg.structureVariantId = kRxPgnEnableListF2StdSvId;
		msg.variant = RxPgnEnableListF2Variant::Standard;
		msg.totalListSize = total;
		msg.firstSubIdx = first;
		msg.subCount = static_cast<uint8_t>(entries.size());
		msg.entries = std::move(entries);
		return msg;
	}

	RxPgnEnableListF2Response makeRxProp(uint8_t xid, std::vector<uint8_t> dp0,
										 std::vector<uint8_t> dp1)
	{
		RxPgnEnableListF2Response msg;
		msg.transferId = xid;
		msg.structureVariantId = kRxPgnEnableListF2PropSvId;
		msg.variant = RxPgnEnableListF2Variant::Proprietary;
		msg.propDp0Bitmap = std::move(dp0);
		msg.propDp1Bitmap = std::move(dp1);
		return msg;
	}

	TxPgnEnableListF2Response makeTxStd(uint8_t xid, uint8_t total, uint8_t first,
										std::vector<TxPgnEnableEntry> entries)
	{
		TxPgnEnableListF2Response msg;
		msg.transferId = xid;
		msg.structureVariantId = kTxPgnEnableListF2StdSvId;
		msg.variant = TxPgnEnableListF2Variant::Standard;
		msg.stdTotalListSize = total;
		msg.stdFirstSubIdx = first;
		msg.stdSubCount = static_cast<uint8_t>(entries.size());
		msg.stdEntries = std::move(entries);
		return msg;
	}

	TxPgnEnableListF2Response makeTxProp(uint8_t xid, std::vector<uint8_t> dp0,
										 std::vector<uint8_t> dp1)
	{
		TxPgnEnableListF2Response msg;
		msg.transferId = xid;
		msg.structureVariantId = kPgnEnableListF2PropSvId;
		msg.variant = TxPgnEnableListF2Variant::Proprietary;
		msg.propDp0Bitmap = std::move(dp0);
		msg.propDp1Bitmap = std::move(dp1);
		return msg;
	}
} /* namespace */

/* Rx F2 accumulator -------------------------------------------------------- */

TEST_F(PgnListManagementTest, RxAccumulator_SingleMessageFullList)
{
	/* New-firmware path: standard sub-list arrives, accumulator waits for the
	   proprietary message to signal Done (NGXSW-3329). */
	RxPgnEnableListF2Accumulator acc;
	const auto msg = makeRxSubList(5, 2, 0, {{0x01, 0x01}, {0x02, 0x01}});
	EXPECT_EQ(acc.feed(msg, m_error), PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeRxProp(5, std::vector<uint8_t>(32, 0), std::vector<uint8_t>(32, 0)),
					   m_error),
			  PgnListAccumulatorStatus::Done);
	EXPECT_TRUE(m_error.empty());
	EXPECT_EQ(acc.result().transferId, 5u);
	EXPECT_EQ(acc.result().totalListSize, 2u);
	ASSERT_EQ(acc.result().entries.size(), 2u);
	EXPECT_EQ(acc.result().entries[0].pgnIndex, 0x01u);
	EXPECT_EQ(acc.result().entries[1].pgnIndex, 0x02u);
	EXPECT_TRUE(acc.result().proprietaryReceived);
}

TEST_F(PgnListManagementTest, RxAccumulator_ThreeSubListTrain)
{
	RxPgnEnableListF2Accumulator acc;
	std::vector<RxPgnEnableEntry> e1(96), e2(96), e3(8);
	for (std::size_t i = 0; i < e1.size(); ++i) e1[i] = {static_cast<uint8_t>(i), 1};
	for (std::size_t i = 0; i < e2.size(); ++i)
		e2[i] = {static_cast<uint8_t>(96 + i), 1};
	for (std::size_t i = 0; i < e3.size(); ++i)
		e3[i] = {static_cast<uint8_t>(192 + i), 1};

	EXPECT_EQ(acc.feed(makeRxSubList(7, 200, 0, e1), m_error),
			  PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeRxSubList(7, 200, 96, e2), m_error),
			  PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeRxSubList(7, 200, 192, e3), m_error),
			  PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeRxProp(7, std::vector<uint8_t>(32, 0), std::vector<uint8_t>(32, 0)),
					   m_error),
			  PgnListAccumulatorStatus::Done);
	EXPECT_TRUE(m_error.empty());
	EXPECT_EQ(acc.result().entries.size(), 200u);
	EXPECT_EQ(acc.result().entries[0].pgnIndex, 0x00u);
	EXPECT_EQ(acc.result().entries[199].pgnIndex, 199u);
}

TEST_F(PgnListManagementTest, RxAccumulator_TransferIdMismatch)
{
	RxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeRxSubList(1, 4, 0, {{0x10, 1}, {0x11, 1}}), m_error);
	EXPECT_EQ(acc.feed(makeRxSubList(2, 4, 2, {{0x12, 1}, {0x13, 1}}), m_error),
			  PgnListAccumulatorStatus::Mismatch);
	EXPECT_NE(m_error.find("transferId"), std::string::npos);
}

TEST_F(PgnListManagementTest, RxAccumulator_RepeatedSubListDoesNotDoubleCount)
{
	RxPgnEnableListF2Accumulator acc;
	const auto sub = makeRxSubList(3, 4, 0, {{0xAA, 1}, {0xBB, 1}});
	EXPECT_EQ(acc.feed(sub, m_error), PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(sub, m_error), PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeRxSubList(3, 4, 2, {{0xCC, 1}, {0xDD, 1}}), m_error),
			  PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeRxProp(3, std::vector<uint8_t>(32, 0), std::vector<uint8_t>(32, 0)),
					   m_error),
			  PgnListAccumulatorStatus::Done);
}

TEST_F(PgnListManagementTest, RxAccumulator_LegacyFirmware_NoProprietary_CompletesOnStandard)
{
	/* Model-gate path: when supportsProprietary is set false (e.g. NGT-1
	   detected via modelId in the BEM response header), the accumulator
	   completes as soon as the standard sub-list train is full. */
	RxPgnEnableListF2Accumulator acc;
	acc.setSupportsProprietary(false);
	const auto msg = makeRxSubList(11, 2, 0, {{0x01, 0x01}, {0x02, 0x01}});
	EXPECT_EQ(acc.feed(msg, m_error), PgnListAccumulatorStatus::Done);
	EXPECT_TRUE(m_error.empty());
	EXPECT_FALSE(acc.result().proprietaryReceived);
	ASSERT_EQ(acc.result().entries.size(), 2u);
	EXPECT_EQ(acc.result().entries[0].pgnIndex, 0x01u);
}

TEST_F(PgnListManagementTest, RxAccumulator_PropDP0BitMapping)
{
	/* dp0[0] bit 0 -> PGN 0xFF00, bit 2 -> PGN 0xFF02 */
	RxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeRxSubList(4, 0, 0, {}), m_error);
	std::vector<uint8_t> dp0(32, 0);
	dp0[0] = 0x05;
	EXPECT_EQ(acc.feed(makeRxProp(4, dp0, std::vector<uint8_t>(32, 0)), m_error),
			  PgnListAccumulatorStatus::Done);
	const auto& pgns = acc.result().proprietary.enabledPgns;
	ASSERT_EQ(pgns.size(), 2u);
	EXPECT_EQ(pgns[0], 0x0000FF00u);
	EXPECT_EQ(pgns[1], 0x0000FF02u);
}

TEST_F(PgnListManagementTest, RxAccumulator_PropDP1BitMapping)
{
	/* dp1[0] bit 0 -> PGN 0x1FF00, dp1[1] bit 7 -> PGN 0x1FF0F */
	RxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeRxSubList(6, 0, 0, {}), m_error);
	std::vector<uint8_t> dp1(32, 0);
	dp1[0] = 0x01;
	dp1[1] = 0x80;
	EXPECT_EQ(acc.feed(makeRxProp(6, std::vector<uint8_t>(32, 0), dp1), m_error),
			  PgnListAccumulatorStatus::Done);
	const auto& pgns = acc.result().proprietary.enabledPgns;
	ASSERT_EQ(pgns.size(), 2u);
	EXPECT_EQ(pgns[0], 0x0001FF00u);
	EXPECT_EQ(pgns[1], 0x0001FF0Fu);
}

TEST_F(PgnListManagementTest, RxPgnEnableListF2_DecodeProprietaryResponse)
{
	/* xid=02, SVID=0x1103, dp0Size=2, dp0=[01,00], dp1Size=1, dp1=[20] */
	const std::vector<uint8_t> data = {
		0x02,					/* xid */
		0x03, 0x11, 0x00, 0x00, /* SV_DIG_PropEnableList0 */
		0x02, 0x01, 0x00,		/* dp0 size + dp0 bytes */
		0x01, 0x20				/* dp1 size + dp1 byte */
	};

	RxPgnEnableListF2Response response;
	EXPECT_TRUE(decodeRxPgnEnableListF2Response(data, response, m_error));
	EXPECT_EQ(response.variant, RxPgnEnableListF2Variant::Proprietary);
	ASSERT_EQ(response.propDp0Bitmap.size(), 2u);
	EXPECT_EQ(response.propDp0Bitmap[0], 0x01u);
	ASSERT_EQ(response.propDp1Bitmap.size(), 1u);
	EXPECT_EQ(response.propDp1Bitmap[0], 0x20u);
}

/* Tx F2 accumulator -------------------------------------------------------- */

TEST_F(PgnListManagementTest, TxAccumulator_StdOnlyNeverDone)
{
	TxPgnEnableListF2Accumulator acc;
	EXPECT_EQ(acc.feed(makeTxStd(4, 1, 0, {{0x01, 3, 100}}), m_error),
			  PgnListAccumulatorStatus::Continue);
	EXPECT_FALSE(acc.result().proprietaryReceived);
}

TEST_F(PgnListManagementTest, TxAccumulator_EmptyStdPlusEmptyProp)
{
	TxPgnEnableListF2Accumulator acc;
	EXPECT_EQ(acc.feed(makeTxStd(9, 0, 0, {}), m_error),
			  PgnListAccumulatorStatus::Continue);
	EXPECT_EQ(acc.feed(makeTxProp(9, std::vector<uint8_t>(32, 0),
								  std::vector<uint8_t>(32, 0)),
					   m_error),
			  PgnListAccumulatorStatus::Done);
	EXPECT_TRUE(acc.result().proprietaryReceived);
	EXPECT_TRUE(acc.result().proprietary.enabledPgns.empty());
}

TEST_F(PgnListManagementTest, TxAccumulator_DP0LutByte0_0x05_yields_FF00_and_FF02)
{
	TxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeTxStd(2, 0, 0, {}), m_error);
	std::vector<uint8_t> dp0(32, 0);
	dp0[0] = 0x05; /* bits 0 and 2 */
	EXPECT_EQ(acc.feed(makeTxProp(2, dp0, std::vector<uint8_t>(32, 0)), m_error),
			  PgnListAccumulatorStatus::Done);
	const auto& pgns = acc.result().proprietary.enabledPgns;
	ASSERT_EQ(pgns.size(), 2u);
	EXPECT_EQ(pgns[0], 0x0000FF00u);
	EXPECT_EQ(pgns[1], 0x0000FF02u);
}

TEST_F(PgnListManagementTest, TxAccumulator_DP1LutByte1Bit7_yields_1FF0F)
{
	TxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeTxStd(8, 0, 0, {}), m_error);
	std::vector<uint8_t> dp1(32, 0);
	dp1[1] = 0x80; /* bit 7 of byte 1 → offset 15 */
	EXPECT_EQ(acc.feed(makeTxProp(8, std::vector<uint8_t>(32, 0), dp1), m_error),
			  PgnListAccumulatorStatus::Done);
	const auto& pgns = acc.result().proprietary.enabledPgns;
	ASSERT_EQ(pgns.size(), 1u);
	EXPECT_EQ(pgns[0], 0x0001FF0Fu);
}

TEST_F(PgnListManagementTest, TxAccumulator_BothPagesSortedDp0ThenDp1)
{
	TxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeTxStd(11, 0, 0, {}), m_error);
	std::vector<uint8_t> dp0(32, 0), dp1(32, 0);
	dp0[0] = 0x02;       /* PGN 0xFF01 */
	dp0[31] = 0x80;      /* PGN 0xFFFF */
	dp1[0] = 0x01;       /* PGN 0x1FF00 */
	(void)acc.feed(makeTxProp(11, dp0, dp1), m_error);
	const auto& pgns = acc.result().proprietary.enabledPgns;
	ASSERT_EQ(pgns.size(), 3u);
	EXPECT_EQ(pgns[0], 0x0000FF01u);
	EXPECT_EQ(pgns[1], 0x0000FFFFu);
	EXPECT_EQ(pgns[2], 0x0001FF00u);
}

TEST_F(PgnListManagementTest, TxAccumulator_RawLutsPreserved)
{
	TxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeTxStd(1, 0, 0, {}), m_error);
	std::vector<uint8_t> dp0(32, 0), dp1(32, 0);
	dp0[5] = 0xA5;
	dp1[10] = 0x42;
	(void)acc.feed(makeTxProp(1, dp0, dp1), m_error);
	EXPECT_EQ(acc.result().proprietary.dp0RawLut[5], 0xA5u);
	EXPECT_EQ(acc.result().proprietary.dp1RawLut[10], 0x42u);
}

TEST_F(PgnListManagementTest, TxAccumulator_TransferIdMismatchOnProp)
{
	TxPgnEnableListF2Accumulator acc;
	(void)acc.feed(makeTxStd(5, 1, 0, {{0x01, 3, 100}}), m_error);
	m_error.clear();
	EXPECT_EQ(acc.feed(makeTxProp(6, std::vector<uint8_t>(32, 0),
								  std::vector<uint8_t>(32, 0)),
					   m_error),
			  PgnListAccumulatorStatus::Mismatch);
	EXPECT_NE(m_error.find("transferId"), std::string::npos);
}

/* Multi-reply correlator --------------------------------------------------- */

namespace
{
	BemResponse makeBemResponse(BemCommandId cmd, std::vector<uint8_t> data = {})
	{
		BemResponse r;
		r.header.bstId = BstId::Bem_GP_A0;
		r.header.bemId = static_cast<uint8_t>(cmd);
		r.header.errorCode = 0;
		r.data = std::move(data);
		return r;
	}
} /* namespace */

TEST_F(PgnListManagementTest, MultiReplyCorrelator_PredicateFalseThenTrue)
{
	BemProtocol bem;
	int callbackCount = 0;
	int predicateCount = 0;

	auto isComplete = [&predicateCount](const BemResponse&) {
		return ++predicateCount == 2;
	};
	auto callback = [&callbackCount](const std::optional<BemResponse>&, ErrorCode,
									 std::string_view) { ++callbackCount; };

	bem.registerMultiReplyRequest(BemCommandId::GetSetRxPgnEnableListF2, BstId::Bem_PG_A1,
								  std::chrono::seconds(10), isComplete, callback);

	const auto rsp = makeBemResponse(BemCommandId::GetSetRxPgnEnableListF2);
	EXPECT_TRUE(bem.correlateResponse(rsp));
	EXPECT_EQ(callbackCount, 1);
	EXPECT_EQ(predicateCount, 1);
	EXPECT_EQ(bem.pendingRequestCount(), 1u);

	EXPECT_TRUE(bem.correlateResponse(rsp));
	EXPECT_EQ(callbackCount, 2);
	EXPECT_EQ(predicateCount, 2);
	EXPECT_EQ(bem.pendingRequestCount(), 0u);
}

TEST_F(PgnListManagementTest, MultiReplyCorrelator_TimeoutWhileWaitingFiresCallback)
{
	BemProtocol bem;
	int timeoutCount = 0;
	auto isComplete = [](const BemResponse&) { return false; };
	auto callback = [&timeoutCount](const std::optional<BemResponse>& rsp, ErrorCode ec,
									std::string_view) {
		if (ec == ErrorCode::Timeout && !rsp.has_value()) {
			++timeoutCount;
		}
	};

	bem.registerMultiReplyRequest(BemCommandId::GetSetRxPgnEnableListF2, BstId::Bem_PG_A1,
								  std::chrono::milliseconds(0), isComplete, callback);

	std::this_thread::sleep_for(std::chrono::milliseconds(1));
	const auto fired = bem.processTimeouts();
	EXPECT_EQ(fired, 1u);
	EXPECT_EQ(timeoutCount, 1);
	EXPECT_EQ(bem.pendingRequestCount(), 0u);
}

TEST_F(PgnListManagementTest, MultiReplyCorrelator_ResponseRefreshesInactivityWindow)
{
	BemProtocol bem;
	auto isComplete = [](const BemResponse&) { return false; };
	auto callback = [](const std::optional<BemResponse>&, ErrorCode, std::string_view) {};

	/* Long enough that the second response, delivered after a short pause,
	   refreshes sentAt so the immediately-following timeout sweep finds the
	   request still inside its window. */
	bem.registerMultiReplyRequest(BemCommandId::GetSetRxPgnEnableListF2, BstId::Bem_PG_A1,
								  std::chrono::milliseconds(50), isComplete, callback);

	std::this_thread::sleep_for(std::chrono::milliseconds(30));
	const auto rsp = makeBemResponse(BemCommandId::GetSetRxPgnEnableListF2);
	EXPECT_TRUE(bem.correlateResponse(rsp));   /* refreshes sentAt */
	EXPECT_EQ(bem.processTimeouts(), 0u);      /* still within window */
	EXPECT_EQ(bem.pendingRequestCount(), 1u);
}

} /* namespace Test */
} /* namespace Sdk */
} /* namespace Actisense */
