#include <cxxtest/TestSuite.h>

#include "common/crc.h"
#include "common/macresman.h"
#include "common/memstream.h"

class MacBinaryTestSuite : public CxxTest::TestSuite {
	static bool accepts(uint32 dataSize, uint32 resourceSize, uint32 fileSize) {
		byte file[257] = {};
		file[1] = 1;
		file[2] = 'x';
		WRITE_BE_UINT32(file + 83, dataSize);
		WRITE_BE_UINT32(file + 87, resourceSize);
		WRITE_BE_UINT16(file + 124, Common::CRC_BINHEX().crcFast(file, 124));
		Common::MemoryReadStream stream(file, fileSize);
		return Common::MacResManager::isMacBinary(stream);
	}
public:
	void testUnpaddedDataOnlyFork() {
		TS_ASSERT(accepts(3, 0, 131));
		TS_ASSERT(accepts(3, 0, 256));
		TS_ASSERT(!accepts(3, 0, 130));
	}

	void testResourceForkStartsOnNextBoundary() {
		TS_ASSERT(accepts(3, 1, 257));
		TS_ASSERT(!accepts(3, 1, 132));
		TS_ASSERT(!accepts(0xffffffffU, 1, 257));
	}
};
