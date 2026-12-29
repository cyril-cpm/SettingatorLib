#pragma once

#include "Definitions.h"
#include "esp_log.h"
#include "esp_log_buffer.h"
#include "esp_system.h"
#include "sdkconfig.h"
#include <array>
#include <cstdint>
#include <cstring>

class MessageBuffer
{
	public:

		MessageBuffer() = default;
		~MessageBuffer() = default;

		uint8_t& operator[] (uint16_t pos) {
			return fMessageBuffer[(pos >= CONFIG_STR_MESSAGE_BUFFER_SIZE ? 0 : pos)];
		}

		uint8_t*	data() { return fMessageBuffer.data(); }
		uint16_t	len() { return fLen; }

		void		SetLen(const uint16_t len) {
			fLen = len;
		}

	private:

		std::array<uint8_t, CONFIG_STR_MESSAGE_BUFFER_SIZE> fMessageBuffer;

		uint16_t	fLen = 0;
};

inline MessageBuffer messageBuffer;

class CircularBuffer
{
	public:

		bool			Write(const uint8_t* buf, const uint16_t len);

		const uint8_t&	operator[] (uint16_t pos) const {
			return fBuf[(fHead + pos) % CONFIG_STR_CIRCULAR_BUFFER_SIZE];
		}

		bool			CopyTo(MessageBuffer& destBuffer, uint16_t len) const {
			if (len > CONFIG_STR_MESSAGE_BUFFER_SIZE || len > CONFIG_STR_CIRCULAR_BUFFER_SIZE)
				return false;

			if (fHead + len > CONFIG_STR_CIRCULAR_BUFFER_SIZE)
			{
				uint16_t remaining = CONFIG_STR_CIRCULAR_BUFFER_SIZE - fHead;
				uint16_t overflow = len - remaining;

				if (std::memcpy(destBuffer.data(), fBuf.data() + fHead, remaining) &&
					std::memcpy(destBuffer.data() + remaining, fBuf.data(), overflow))
				{
					destBuffer.SetLen(len);
					return true;
				}
			}
			else
			{
				if (std::memcpy(destBuffer.data(), fBuf.data() + fHead, len))
				{
					destBuffer.SetLen(len);
					return true;
				}
			}
			return false;
		}

		uint16_t		GetContentLength() const {
			if (fTail >= fHead)
				return fTail - fHead;
			
			return (CONFIG_STR_CIRCULAR_BUFFER_SIZE - fHead) + fTail + 1;
		}

		void			CrunchGarbage() { fHead = fTail; }

		void			OffsetHead(uint16_t offset) {
			fHead = (fHead + offset) % CONFIG_STR_CIRCULAR_BUFFER_SIZE;
		}

		void			OffsetTail(uint16_t offset) {
			fTail = (fTail + offset) % CONFIG_STR_CIRCULAR_BUFFER_SIZE;
		}

		uint16_t		GetRemainingLength() const {
			if (fHead > fTail)
				return fHead - fTail;

			return fHead + CONFIG_STR_CIRCULAR_BUFFER_SIZE - fTail - 1;
		}

		uint16_t		GetContingousRemainingLength() const {
			if (fTail < fHead)
				return fHead - fTail;

			return CONFIG_STR_CIRCULAR_BUFFER_SIZE - fTail - (fHead ? 0 : 1);
		}

		uint8_t*		GetHeadPtr() { return &fBuf[fHead]; }
		uint8_t*		GetTailPtr() { return &fBuf[fTail]; }

		uint16_t		GetHeadPos() const { return fHead; }
		uint16_t		GetTailPos() const { return fTail; }

		uint8_t*		GetAfterTail() { return &fBuf[fTail+1]; }

		void			LogContent() const {
			ESP_LOG_BUFFER_HEX("BUFFER", &fBuf[fHead], fTail - fHead);
		}

		void			LogWholeBuffer() const {
			ESP_LOG_BUFFER_HEX("BUFFER", fBuf.data(), fBuf.size());
		}

		bool			FetchCS(const char* logTag = "CIRCULAR_BUFFER") {
			// Trame des servos (manuel, sections 1.1 et 1.2) :
			// 0xFF 0xFF | ID | Length | Instruction ou Error | Params... | CheckSum
			// Length = nombre de params + 2
			// CheckSum = ~(ID + Length + Instruction + Params), octet de poids faible
			//
			// Retourne true si une trame complète et valide commence à la tête du buffer.
			// Sa taille totale est alors (*this)[3] + 4.
			static constexpr uint8_t	header = 0xFF;
			static constexpr uint16_t	minPacketLength = 6;

			uint16_t contentLength = GetContentLength();

			// Avance jusqu'à l'en-tête. L'ID ne pouvant pas valoir 0xFF, un troisième
			// 0xFF signifie que l'en-tête commence un octet plus loin
			while (contentLength >= 2 &&
					((*this)[0] != header ||
					 (*this)[1] != header ||
					 (contentLength > 2 && (*this)[2] == header)))
			{
				OffsetHead(1);
				contentLength--;
			}

			if (contentLength < minPacketLength)
				return false;

			const uint8_t length = (*this)[3];
			const uint16_t packetLength = length + 4;

			if (length < 2 || packetLength > CONFIG_STR_MESSAGE_BUFFER_SIZE)
			{
				ESP_LOGD(logTag, "Invalid length %d", length);
				OffsetHead(1);
				return false;
			}

			if (packetLength > contentLength)
				return false;

			uint8_t sum = 0;

			for (uint16_t i = 2; i < packetLength - 1; i++)
				sum += (*this)[i];

			const uint8_t checkSum = static_cast<uint8_t>(~sum);

			if ((*this)[packetLength - 1] != checkSum)
			{
				ESP_LOGD(
						logTag,
						"Bad checksum: received 0x%02X, computed 0x%02X",
						(*this)[packetLength - 1],
						checkSum
					);

				// On ne saute qu'un octet : Length est peut-être corrompu
				OffsetHead(1);
				return false;
			}

			return true;
		}

		bool			Fetch(
				const uint8_t startFrame,
				const uint8_t endFrame,
				const char* logTag = "CIRCULAR_BUFFER"
			) {
			uint16_t contentLength = GetContentLength();

			if (!contentLength)
				return false;

			uint16_t i = 0;

			for (; i < contentLength && (*this)[i] != startFrame; i++);

			OffsetHead(i);

			if (i >= contentLength)
			{
				ESP_LOGD(logTag, "Not enough content %d", contentLength);
				return false;
			}

			uint16_t msgLength = ((*this)[1] << 8) + (*this)[2];

			if (msgLength > contentLength)
			{
				ESP_LOGD(logTag, "msgLength %d > content %d", msgLength, contentLength);
				ESP_LOGD(
						logTag,
						"head: %d, tail: %d",
						GetHeadPos(),
						GetTailPos()
					);

				LogWholeBuffer();
				return false;
			}

			if ((*this)[msgLength - 1] != endFrame)
			{
				ESP_LOGD(
						logTag,
						"End Frame not found at (*this)[msgLength] %d length: %d",
						(*this)[msgLength],
						msgLength
					);

				ESP_LOGD(
						logTag,
						"head: %d\ttail: %d",
						GetHeadPos(),
						GetTailPos()
					);

				LogContent();
				LogWholeBuffer();


				for (; i <= contentLength && (*this)[i] != startFrame; i++);

				OffsetHead(i);

				ESP_LOGD(
						logTag,
						"head offseted of %d, result is %d",
						i, GetHeadPos()
					);
				return false;
			}

			return true;
		}

	private:

		std::array<uint8_t, CONFIG_STR_CIRCULAR_BUFFER_SIZE>	fBuf;
		
		uint16_t	fHead = 0;
		uint16_t	fTail = 0;
};

