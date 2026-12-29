#pragma once

#include "Definitions.h"

#if CONFIG_STR_HAS_SETTINGATOR

#include "Settingator.h"
#include "Setting.h"

template <typename T>
class STR_Type
{
	public:

		STR_Type(const char* name, void (*callback)() = nullptr) {

			Setting::Type	type;
			size_t valueSize = sizeof(fValue);

			if constexpr (std::is_same_v<T, uint8_t> || std::is_same_v<T, uint8_t&>)
				type = Setting::Type::UInt8;
			else if constexpr (std::is_same_v<T, uint16_t> || std::is_same_v<T, uint16_t&>)
				type = Setting::Type::UInt16;
			else if constexpr (std::is_same_v<T, uint32_t> || std::is_same_v<T, uint32_t&>)
				type = Setting::Type::UInt32;
			else if constexpr (std::is_same_v<T, int8_t> || std::is_same_v<T, int8_t&>)
				type = Setting::Type::Int8;
			else if constexpr (std::is_same_v<T, int16_t> || std::is_same_v<T, int16_t&>)
				type = Setting::Type::Int16;
			else if constexpr (std::is_same_v<T, int32_t> || std::is_same_v<T, int32_t&>)
				type = Setting::Type::Int32;
			else if constexpr (std::is_same_v<T, float> || std::is_same_v<T, float&>)
				type = Setting::Type::Float;
			else if constexpr (std::is_same_v<T, bool> || std::is_same_v<T, bool&>)
				type = Setting::Type::Bool;
			else if constexpr (std::is_same_v<T, std::array<uint8_t, 256>>)
			{
				valueSize = 0;
				type = Setting::Type::Buffer;
			}
			
			fRef = STR.AddSetting(type, &fValue, valueSize, name, callback);

			fSetting = STR.GetSettingByRef(fRef);

		}


		STR_Type(T value, const char* name = nullptr) : STR_Type(name)
		{
			fValue = value;
		}

		void SetCallback(void (*callback)())
		{
			if (fSetting)
				fSetting->get().setCallback(callback);
		}

		uint8_t GetDataSize()
		{
			if (fSetting)
				return fSetting->get().getDataSize();

			return 0;
		}

		void	SetDataSize(uint8_t size)
		{
			if (fSetting)
				fSetting->get().SetDataSize(size);
		}

		void Update()
		{
			STR.SendUpdateMessage(fRef);
		}

		void AutoUpdate()
		{
			if (fAutoUpdate)
				STR.SendUpdateMessage(fRef);
		}

		void SetAutoUpdate(bool value)
		{
			fAutoUpdate = value;
		}

		operator T&()
		{
			return fValue;
		}

		void	operator=(T value)
		{
			fValue = value;
			AutoUpdate();
		}

		void	operator+=(T value)
		{
			fValue += value;
			AutoUpdate();
		}

		void	operator-=(T value)
		{
			fValue -= value;
			AutoUpdate();
		}

		T		operator++()
		{
			return ++fValue;
			AutoUpdate();
		}

		T		operator--()
		{
			return --fValue;
			AutoUpdate();
		}

		T		operator++(int)
		{
			return fValue++;
			AutoUpdate();
		}

		T		operator--(int)
		{
			return fValue--;
			AutoUpdate();
		}

	protected:
		bool	fAutoUpdate = false;
		setting_ref fRef = 0;
		std::optional<std::reference_wrapper<Setting>>	fSetting;

		T			fValue;

	private:
		STR_Type();
};


typedef STR_Type<float> STR_Float;
typedef STR_Type<bool> STR_Bool;
typedef STR_Type<uint8_t> STR_UInt8;
typedef STR_Type<uint16_t> STR_UInt16;
typedef STR_Type<uint32_t> STR_UInt32;
typedef STR_Type<int8_t> STR_Int8;
typedef STR_Type<int16_t> STR_Int16;
typedef STR_Type<int32_t> STR_Int32;

typedef STR_Type<float&> STR_FloatRef;
typedef STR_Type<bool&> STR_BoolRef;
typedef STR_Type<uint8_t&> STR_UInt8Ref;
typedef STR_Type<uint16_t&> STR_UInt16Ref;
typedef STR_Type<uint32_t&> STR_UInt32Ref;
typedef STR_Type<int8_t&> STR_Int8Ref;
typedef STR_Type<int16_t&> STR_Int16Ref;
typedef STR_Type<int32_t&> STR_Int32Ref;

#endif
