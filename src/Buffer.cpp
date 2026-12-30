#include "Buffer.h"
#include "Definitions.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include "MiscDef.h"
#include "esp_log_buffer.h"
#include "sdkconfig.h"

static const char* tag("BUFFER");

bool CircularBuffer::Write(const uint8_t* buf, const uint16_t len)
{
	ESP_LOGD(tag, "CircularBuffer::Write()");

	if (len > GetRemainingLength())
	{
		LOG("CircularBuffer::Write()");
		LOG("Not enough space left in CircularBuffer (%d), needed %d", GetRemainingLength(), len);
		LOG("fHead: %d\tfTail: %d", fHead, fTail);
		ESP_LOG_BUFFER_HEX(tag, buf, len);
		return false;
	}

	// Octets avant la fin du tableau, le reste reboucle au début
	const uint16_t firstPart = std::min<uint16_t>(len, CONFIG_STR_CIRCULAR_BUFFER_SIZE - fTail);

	std::memcpy(fBuf.data() + fTail, buf, firstPart);
	std::memcpy(fBuf.data(), buf + firstPart, len - firstPart);

	OffsetTail(len);

	return true;
}
