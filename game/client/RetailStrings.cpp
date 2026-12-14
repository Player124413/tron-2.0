#include "Stdafx.h"
#include "RetailStrings.h"
#include "ClientResShared.h"
#include "base/ClientUtilities.h"

#include <cstring>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
	const char* const kRetailResourceFile = "CRES.DLL";
	const uint32 kResourceTypeString = 6;
	const uint32 kSubdirectoryFlag = 0x80000000;

	class CPEImage
	{
	public:
		explicit CPEImage(const std::vector<uint8>& data) : m_Data(data) {}

		bool Read16(uint32 nOffset, uint16& nValue) const
		{
			if (nOffset + 2 > m_Data.size()) return false;
			nValue = (uint16)(m_Data[nOffset] | (m_Data[nOffset + 1] << 8));
			return true;
		}

		bool Read32(uint32 nOffset, uint32& nValue) const
		{
			if (nOffset + 4 > m_Data.size()) return false;
			nValue = (uint32)m_Data[nOffset] | ((uint32)m_Data[nOffset + 1] << 8) |
				((uint32)m_Data[nOffset + 2] << 16) | ((uint32)m_Data[nOffset + 3] << 24);
			return true;
		}

		bool Init()
		{
			uint32 nPEOffset;
			uint32 nSignature;
			if (!Read32(0x3C, nPEOffset) || !Read32(nPEOffset, nSignature) || nSignature != 0x00004550)
				return false;

			uint32 nCoff = nPEOffset + 4;
			uint16 nSections, nOptionalSize, nMagic;
			if (!Read16(nCoff + 2, nSections) || !Read16(nCoff + 16, nOptionalSize))
				return false;

			uint32 nOptional = nCoff + 20;
			if (!Read16(nOptional, nMagic) || nMagic != 0x10B)
				return false;

			// Data directory 2 of a PE32 optional header is the resource table.
			if (!Read32(nOptional + 112, m_nResourceRVA))
				return false;

			uint32 nSectionTable = nOptional + nOptionalSize;
			for (uint16 i = 0; i < nSections; ++i)
			{
				uint32 nSection = nSectionTable + i * 40;
				Section s;
				if (!Read32(nSection + 8, s.nVirtualSize) || !Read32(nSection + 12, s.nVirtualAddress) ||
					!Read32(nSection + 16, s.nRawSize) || !Read32(nSection + 20, s.nRawOffset))
					return false;
				m_Sections.push_back(s);
			}

			return RVAToOffset(m_nResourceRVA, m_nResourceOffset);
		}

		bool RVAToOffset(uint32 nRVA, uint32& nOffset) const
		{
			for (const Section& s : m_Sections)
			{
				uint32 nSize = s.nVirtualSize ? s.nVirtualSize : s.nRawSize;
				if (nRVA >= s.nVirtualAddress && nRVA < s.nVirtualAddress + nSize)
				{
					nOffset = nRVA - s.nVirtualAddress + s.nRawOffset;
					return true;
				}
			}
			return false;
		}

		// Calls fn(nId, nEntryValue) for each entry of the resource directory at nDirOffset.
		template <typename Fn>
		bool ForEachEntry(uint32 nDirOffset, Fn fn) const
		{
			uint16 nNamed, nIds;
			uint32 nDir = m_nResourceOffset + nDirOffset;
			if (!Read16(nDir + 12, nNamed) || !Read16(nDir + 14, nIds))
				return false;

			for (uint32 i = 0; i < (uint32)nNamed + nIds; ++i)
			{
				uint32 nName, nValue;
				if (!Read32(nDir + 16 + i * 8, nName) || !Read32(nDir + 20 + i * 8, nValue))
					return false;
				fn(nName, nValue);
			}
			return true;
		}

		uint32 ResourceOffset() const { return m_nResourceOffset; }
		const std::vector<uint8>& Data() const { return m_Data; }

	private:
		struct Section
		{
			uint32 nVirtualSize;
			uint32 nVirtualAddress;
			uint32 nRawSize;
			uint32 nRawOffset;
		};

		const std::vector<uint8>& m_Data;
		std::vector<Section> m_Sections;
		uint32 m_nResourceRVA = 0;
		uint32 m_nResourceOffset = 0;
	};

	// Windows LoadStringA converts to code page 1252. Characters outside it become '?'.
	char ToCodePage1252(uint16 c)
	{
		if (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) return (char)c;
		switch (c)
		{
			case 0x2018: return (char)0x91;
			case 0x2019: return (char)0x92;
			case 0x201C: return (char)0x93;
			case 0x201D: return (char)0x94;
			case 0x2022: return (char)0x95;
			case 0x2013: return (char)0x96;
			case 0x2014: return (char)0x97;
			case 0x2026: return (char)0x85;
			case 0x2122: return (char)0x99;
			default: return '?';
		}
	}

	char ToCodePage1251(uint16 c)
	{
		if (c < 0x80) return (char)c;
		if (c >= 0x0410 && c <= 0x042F) return (char)(0xC0 + c - 0x0410);
		if (c >= 0x0430 && c <= 0x044F) return (char)(0xE0 + c - 0x0430);
		if (c >= 0x0402 && c <= 0x040F) return (char)(0x80 + c - 0x0402);
		if (c >= 0x0452 && c <= 0x045F) return (char)(0x90 + c - 0x0452);
		switch (c)
		{
			case 0x0401: return (char)0xA8;
			case 0x0451: return (char)0xB8;
			case 0x2018: return (char)0x91;
			case 0x2019: return (char)0x92;
			case 0x201C: return (char)0x93;
			case 0x201D: return (char)0x94;
			case 0x2022: return (char)0x95;
			case 0x2013: return (char)0x96;
			case 0x2014: return (char)0x97;
			case 0x2026: return (char)0x85;
			case 0x20AC: return (char)0x88;
			default: return '?';
		}
	}

	void ReadStringBlock(const CPEImage& image, uint32 nBlockId, uint32 nDataEntry,
		std::unordered_map<int, std::string>& table, bool bCyrillic = false)
	{
		uint32 nDataRVA, nDataSize, nDataOffset;
		uint32 nEntry = image.ResourceOffset() + nDataEntry;
		if (!image.Read32(nEntry, nDataRVA) || !image.Read32(nEntry + 4, nDataSize) ||
			!image.RVAToOffset(nDataRVA, nDataOffset))
			return;

		// A block holds 16 strings: block n holds the IDs (n - 1) * 16 to (n - 1) * 16 + 15.
		uint32 nPos = nDataOffset;
		uint32 nEnd = nDataOffset + nDataSize;
		for (uint32 i = 0; i < 16 && nPos + 2 <= nEnd; ++i)
		{
			uint16 nLen;
			if (!image.Read16(nPos, nLen)) return;
			nPos += 2;
			if (nPos + nLen * 2 > nEnd) return;

			if (nLen)
			{
				std::string s;
				s.reserve(nLen);
				for (uint16 c = 0; c < nLen; ++c)
				{
					uint16 ch;
					image.Read16(nPos + c * 2, ch);
					s.push_back(bCyrillic ? ToCodePage1251(ch) : ToCodePage1252(ch));
				}
				table.emplace((int)((nBlockId - 1) * 16 + i), std::move(s));
			}
			nPos += nLen * 2;
		}
	}

	bool ParseStringTable(const std::vector<uint8>& data, std::unordered_map<int, std::string>& table, bool bCyrillic = false)
	{
		CPEImage image(data);
		if (!image.Init()) return false;

		return image.ForEachEntry(0, [&](uint32 nType, uint32 nTypeValue)
		{
			if (nType != kResourceTypeString || !(nTypeValue & kSubdirectoryFlag)) return;

			image.ForEachEntry(nTypeValue & ~kSubdirectoryFlag, [&](uint32 nBlockId, uint32 nBlockValue)
			{
				if (!(nBlockValue & kSubdirectoryFlag)) return;

				bool bDone = false;
				image.ForEachEntry(nBlockValue & ~kSubdirectoryFlag, [&](uint32, uint32 nLangValue)
				{
					// The retail DLL has one language. Use the first one.
					if (bDone || (nLangValue & kSubdirectoryFlag)) return;
					ReadStringBlock(image, nBlockId, nLangValue, table, bCyrillic);
					bDone = true;
				});
			});
		});
	}

	bool ReadRetailFile(std::vector<uint8>& data)
	{
		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile(kRetailResourceFile, &pStream) != LT_OK || !pStream)
			return false;
		data.resize(pStream->GetLen());
		pStream->Read(data.data(), (uint32)data.size());
		pStream->Release();
		return true;
	}

	bool ResourceNameIs(const CPEImage& image, uint32 nName, const char* sName)
	{
		if (!(nName & kSubdirectoryFlag)) return false;
		uint32 nOffset = image.ResourceOffset() + (nName & ~kSubdirectoryFlag);
		uint16 nLen;
		if (!image.Read16(nOffset, nLen) || nLen != strlen(sName)) return false;
		for (uint16 i = 0; i < nLen; ++i)
		{
			uint16 ch;
			if (!image.Read16(nOffset + 2 + i * 2, ch) || toupper(ch) != toupper((unsigned char)sName[i]))
				return false;
		}
		return true;
	}

	// A retail TEXT resource is either ANSI or UTF-16LE with a byte order mark.
	std::string DecodeText(const uint8* pData, uint32 nSize)
	{
		std::string s;
		if (nSize >= 2 && pData[0] == 0xFF && pData[1] == 0xFE)
		{
			for (uint32 i = 2; i + 1 < nSize; i += 2)
			{
				uint16 ch = (uint16)(pData[i] | (pData[i + 1] << 8));
				if (!ch) break;
				s.push_back(ToCodePage1252(ch));
			}
		}
		else
		{
			s.assign((const char*)pData, strnlen((const char*)pData, nSize));
		}
		return s;
	}

	bool FindTextResource(const std::vector<uint8>& data, const char* sName, std::string& text)
	{
		CPEImage image(data);
		if (!image.Init()) return false;

		bool bFound = false;
		image.ForEachEntry(0, [&](uint32 nType, uint32 nTypeValue)
		{
			if (bFound || !ResourceNameIs(image, nType, "TEXT") || !(nTypeValue & kSubdirectoryFlag)) return;

			image.ForEachEntry(nTypeValue & ~kSubdirectoryFlag, [&](uint32 nName, uint32 nNameValue)
			{
				if (bFound || !ResourceNameIs(image, nName, sName) || !(nNameValue & kSubdirectoryFlag)) return;

				image.ForEachEntry(nNameValue & ~kSubdirectoryFlag, [&](uint32, uint32 nLangValue)
				{
					if (bFound || (nLangValue & kSubdirectoryFlag)) return;
					uint32 nDataRVA, nDataSize, nDataOffset;
					uint32 nEntry = image.ResourceOffset() + nLangValue;
					if (!image.Read32(nEntry, nDataRVA) || !image.Read32(nEntry + 4, nDataSize) ||
						!image.RVAToOffset(nDataRVA, nDataOffset) || nDataOffset + nDataSize > data.size())
						return;
					text = DecodeText(data.data() + nDataOffset, nDataSize);
					bFound = true;
				});
			});
		});
		return bFound;
	}

	const std::unordered_map<int, std::string>& GetRussianTable()
	{
		static std::unordered_map<int, std::string> s_Table;
		static bool s_bLoaded = false;
		if (s_bLoaded) return s_Table;
		s_bLoaded = true;

		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile("CRES.LLD", &pStream) != LT_OK || !pStream)
		{
#ifdef __ANDROID__
			fprintf(stderr, "LTRUS: CRES.LLD is not visible in the mounted resource trees\n");
#endif
			return s_Table;
		}
#ifdef __ANDROID__
		fprintf(stderr, "LTRUS: opened CRES.LLD (%u bytes)\n", (uint32)pStream->GetLen());
#endif

		std::vector<uint8> data(pStream->GetLen());
		pStream->Read(data.data(), (uint32)data.size());
		pStream->Release();
		if (!ParseStringTable(data, s_Table, true))
		{
#ifdef __ANDROID__
			fprintf(stderr, "LTRUS: failed to parse CRES.LLD as a PE string table\n");
#else
			g_pLTClient->CPrint("Cannot read the Russian string table of CRES.LLD.");
#endif
			s_Table.clear();
		}
		else
		{
#ifdef __ANDROID__
			fprintf(stderr, "LTRUS: parsed %u Russian strings\n", (uint32)s_Table.size());
#else
			g_pLTClient->CPrint("Read %u Russian strings from CRES.LLD.", (uint32)s_Table.size());
#endif
		}
		return s_Table;
	}

	const std::unordered_map<int, std::string>& GetRetailTable()
	{
		static std::unordered_map<int, std::string> s_Table;
		static bool s_bLoaded = false;
		if (s_bLoaded) return s_Table;
		s_bLoaded = true;

		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile(kRetailResourceFile, &pStream) != LT_OK || !pStream)
		{
			g_pLTClient->CPrint("Cannot open %s. Mount GameDLL.rez to get the retail dialogue text.", kRetailResourceFile);
			return s_Table;
		}

		std::vector<uint8> data(pStream->GetLen());
		pStream->Read(data.data(), (uint32)data.size());
		pStream->Release();

		if (!ParseStringTable(data, s_Table))
		{
			g_pLTClient->CPrint("Cannot read the string table of %s.", kRetailResourceFile);
		}
		g_pLTClient->CPrint("Read %u strings from %s for the IDs that libCRes lacks.", (uint32)s_Table.size(), kRetailResourceFile);
		return s_Table;
	}

	const char* RussianCustomText(int nId)
	{
		switch (nId)
		{
			case 2558: return "Включить EAX";
			case 2559: return "Включает расширенные звуковые эффекты EAX.";
			// Russian resource fallbacks for the audio and mouse screens. Keep labels
			// concise: these controls share a fixed-width two-column Android layout.
			case 511: return "Производительность";
			case 512: return "Звук";
			case 514: return "Мышь";
			case 528: return "Настройки игры";
			case 755: return "Субтитры";
			case 868: return "Всегда бежать";
			case 30020: return "Сложность";
			case 632: return "Покачивание камеры";
			case 633: return "Покачивание оружия";
			case 637: return "Длительность сообщений";
			case 869: return "Легко";
			case 870: return "Нормальная";
			case 871: return "Сложно";
			case 764: return "Включить или выключить субтитры.";
			case 150: return "Выберите уровень сложности.";
			case 160: return "Включает автоматический бег.";
			case 634: return "Настройка покачивания камеры.";
			case 635: return "Настройка покачивания оружия.";
			case 636: return "Настройка длительности сообщений.";
			case 3245: return "Автонаведение диска";
			case 3246: return "Автонаведение диска на врагов.";
			case 554: return "Настраиваемый";
			case 674: return "Детальные текстуры";
			case 676: return "Отражение окружения";
			case 678: return "Динамическое освещение";
			case 680: return "Тройная буферизация";
			case 783: return "Рельефная сетка";
			case 785: return "Отражение сетки";
			case 818: return "Трилинейная фильтрация";
			case 820: return "Анизотропная фильтрация";
			case 823: return "Следы выстрелов";
			case 830: return "Детализация эффектов окружения";
			case 1073: return "Качество эффектов";
			case 3265: return "Свечение экрана";
			case 3266: return "Включить свечение экрана.";
			case 781: return "Спецэффекты";
			case 1064: return "Высокая";
			case 1065: return "Средняя";
			case 1066: return "Низкая";
			case 779: return "Производительность";
			case 787: return "Разрешение текстур";
			case 588: return "Дисплей";
			case 843: return "Настраиваемый";
			case 841: return "Среднее";
			case 834: return "Громкость музыки";
			case 835: return "Звуковые эффекты";
			case 836: return "Громкость эффектов";
			case 837: return "Качество эффектов";
			case 346: return "Низкое";
			case 347: return "Среднее";
			case 348: return "Высокое";
			case 840: return "Низкое";
			case 842: return "Высокое";
			case 794: return "Высокое";
			case 795: return "Низкое";
			case 963: return "Громкость речи";
			case 1043: return "Качество музыки";
			case 552: return "Обычное";
			case 555: return "Вкл.";
			case 556: return "Выкл.";
			case 557: return "Да";
			case 558: return "Нет";
			case 844: return "Управление мышью";
			case 847: return "Чувствительность мыши";
			case 848: return "Сглаживание мыши";
			case 846: return "Инверсия оси Y";
			case 30121: return "Инверсия камеры светоцикла";
			case 30122: return "Инвертировать управление камерой светоцикла.";
			case 689: return "Настройка громкости звуковых эффектов.";
			case 690: return "Настройка качества звуковых эффектов.";
			case 692: return "Настройка громкости музыки.";
			case 964: return "Настройка громкости речи.";
			case 700: return "Инвертировать вертикальную ось мыши.";
			case 701: return "Включить обзор мышью.";
			case 702: return "Настройка чувствительности мыши.";
			case 703: return "Настройка сглаживания мыши.";
			case 547: return "Качество музыки: низкое или высокое.";
			case 181: return "Настройка громкости звуковых эффектов.";
			case 182: return "Настройка качества звуковых эффектов.";
			case 184: return "Настройка громкости музыки.";
			case 468: return "Настройка громкости речи.";
			case 193: return "Включить обзор мышью.";
			case 194: return "Настройка чувствительности мыши.";
			case 195: return "Настройка сглаживания мыши.";
			case 192: return "Инвертировать вертикальную ось мыши.";
			case 30113: return "Камера светоцикла: вид сзади";
			case 30114: return "Включить вид сзади при езде на светоцикле.";
			case 30115: return "Скорость камеры светоцикла";
			case 30116: return "Скорость поворота камеры светоцикла.";
			case 30117: return "Задержка камеры светоцикла";
			case 30118: return "Задержка поворота камеры светоцикла.";
			case 30119: return "Диалоги во время гонки";
			case 30120: return "Включает диалоги во время гонки на световых циклах.";
			case 1376: return "Покинуть игру";
			case 1365: return "Следующий тип боеприпасов";
			case 1369: return "Показать компас";
			case 1372: return "Перемещение тела";
			case 1373: return "Фонарик";
			case 1374: return "Радио";
			case 1375: return "Предыдущее оружие";
			case 1327: return "Компас";
			case 1331: return "Перемещение тела";
			case 1332: return "Фонарик";
			case 1333: return "Радио";
			case 1334: return "Предыдущее оружие";
			case 30034: return "Ручное управление камерой светового цикла";
			case 30035: return "Переключить камеру светового цикла";
			case 30045: return "Включить ручное управление камерой светового цикла";
			case 30046: return "Переключить камеру светового цикла";
			case 30106: return "Показать результаты матча";
			case 30107: return "Просмотр файлов справки";
			case 30108: return "Просмотр почты";
			case 30109: return "Командный разговор";
			case 30110: return "Показать результаты матча";
			case 30111: return "Просмотр файлов справки";
			case 30112: return "Просмотр почты";
			case 765: return "Тип игры";
			default: return LTNULL;
		}
	}

	std::string Utf8ToCodePage1251(const char* pText)
	{
		std::string out;
		for (const unsigned char* p = (const unsigned char*)pText; *p;)
		{
			uint32 c;
			if (*p < 0x80) { c = *p++; }
			else if ((*p & 0xE0) == 0xC0 && p[1]) { c = ((*p & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
			else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { c = ((*p & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); p += 3; }
			else { out.push_back('?'); ++p; continue; }
			out.push_back(c <= 0xFFFF ? ToCodePage1251((uint16)c) : '?');
		}
		return out;
	}
}

namespace
{
	// The Zog CRES.LLD was built against a different TRON.exe resource-ID layout
	// than this checkout. Translate the common main-menu IDs to their actual
	// string-table IDs instead of displaying unrelated strings at the same IDs.
	int RussianResourceId(int nGameId)
	{
		// The current control/resource headers preserve contiguous ranges, while
		// the Russian executable uses the older compact ranges for control names.
		if (nGameId >= 1284 && nGameId <= 1325) return nGameId - 84;
		if (nGameId >= 1335 && nGameId <= 1363) return nGameId - 135;
		if (nGameId == 1326 || nGameId == 1368) return 1253;
		if (nGameId == 1328 || nGameId == 1370) return 1247;
		if (nGameId == 1329 || nGameId == 1371) return 1248;
		if (nGameId == 1330) return 1249;
		if (nGameId == 1325 || nGameId == 1364) return 1241;
		if (nGameId == 1323 || nGameId == 1366) return 1239;
		if (nGameId == 1324 || nGameId == 1367) return 1240;
		if (nGameId == 30100) return 1205;
		if (nGameId == 30101) return 1206;
		if (nGameId == 30102) return 1249;
		if (nGameId == 30103) return 1208;
		if (nGameId == 30104) return 1228;
		if (nGameId == 30105) return 1239;
		if (nGameId == 1394) return 1224; // team chat action
		switch (nGameId)
		{
			// Menu labels.
			case IDS_SINGLEPLAYER:   return 75;
			case IDS_MULTIPLAYER:    return 76;
			case IDS_OPTIONS:        return 77;
			case IDS_CREDITS:        return 78;
			case IDS_EXIT:           return 79;
			case IDS_NEWGAME:        return 80;
			case IDS_LOADGAME:       return 81;
			case IDS_SAVEGAME:       return 82;
			case IDS_CUSTOM_LEVEL:   return 83;
			case IDS_DISPLAY:        return 84;
			case IDS_SOUND:          return 85;
			case IDS_KEYBOARD:       return 86;
			case IDS_MOUSE:          return 87;
			case IDS_JOYSTICK:       return 88;
			case IDS_CONTROLS:       return 21;
			case IDS_RESTOREDEFAULTS:return 89;
			case IDS_CONFIGURE:      return 90;
			case IDS_PROFILE:        return 110;
			case IDS_RENAME:         return 136;
			case IDS_PROFILE_LIST:   return 122;
			case IDS_56K:            return 112;
			case IDS_CABLE:          return 113;
			case IDS_DSL:            return 114;
			case IDS_T1:             return 115;
			case IDS_T3:             return 116;
			case IDS_BANDWIDTH_CYCLE:return 117;
			case IDS_HELP_BANDWIDTH_CYCLE: return 118;
			case IDS_SCORE:          return 119;
			case IDS_HELP_BANDWIDTH_EDIT: return 120;
			case IDS_BANDWIDTH_EDIT: return 121;
			case IDS_RESUME:         return 123;
			case IDS_CONTINUE_GAME:  return 124;
			case IDS_PRESS_ANY_KEY:  return 47;
			case IDS_PRESSANYKEY:    return 47;

			// Screen titles and common option values in the Zog string table.
			case IDS_TITLE_GAME:             return 2;
			case IDS_TITLE_DIFFICULTY:       return 3;
			case IDS_TITLE_OPTIONS:          return 4;
			case IDS_TITLE_NEWGAME:          return 5;
			case IDS_TITLE_LOADGAME:         return 6;
			case IDS_TITLE_SAVEGAME:         return 7;
			case IDS_TITLE_CUSTOMLEVELS:     return 8;
			case IDS_TITLE_DISPLAYOPTIONS:   return 9;
			case IDS_TITLE_TEXTURE:          return 10;
			case IDS_TITLE_PERFORMANCE:      return 11;
			case IDS_TITLE_SOUND:            return 12;
			case IDS_TITLE_KEYBOARD:         return 13;
			case IDS_TITLE_MOUSE:            return 14;
			case IDS_TITLE_JOYSTICK:         return 15;
			case IDS_TITLE_PROFILE:          return 18;
			case IDS_TITLE_PLAYER:           return 19;
			case IDS_TITLE_CONTROLS:         return 21;
			case IDS_TITLE_CONFIGURE:        return 22;
			case IDS_TITLE_MULTI:            return 23;
			case IDS_TITLE_GAME_OPTIONS:     return 24;
			case IDS_TITLE_ADVDISPLAY:       return 29;
			case IDS_TITLE_EFFECTS:          return 30;
			case IDS_TITLE_JOIN:             return 31;
			case IDS_TITLE_HOST:             return 32;
			case IDS_TITLE_PLAYER_SETUP:     return 34;
			case IDS_TITLE_SYSTEM:           return 40;
			case IDS_TITLE_KEYS:             return 21;
			case IDS_NORMAL:                 return 48;
			case IDS_PERFORMANCE_TEST:      return 49;
			case IDS_CUSTOM:                 return 50;
			case IDS_ON:                     return 51;
			case IDS_OFF:                    return 52;
			case IDS_YES:                    return 53;
			case IDS_NO:                     return 54;
			case IDS_NONE:                   return 55;
			case IDS_FEW:                    return 56;
			case IDS_SOME:                   return 57;
			case IDS_LOTS:                   return 58;
			case IDS_ALL:                    return 59;
			case IDS_CLOSE:                  return 60;
			case IDS_BACK:                   return 62;
			case IDS_CREATE:                 return 63;
			case IDS_LOAD:                   return 64;
			case IDS_DELETE:                 return 65;
			case IDS_OK:                     return 66;
			case IDS_CANCEL:                 return 67;
			case IDS_EMPTY_SLOT:             return 70;
			case IDS_WHEEL_UP:               return 71;
			case IDS_WHEEL_DOWN:             return 72;
			case IDS_NORMALTURN:             return 93;
			case IDS_FASTTURN:               return 94;
			case IDS_LOOKUP:                 return 95;
			case IDS_HEADBOB:                return 126;
			case IDS_WEAPONSWAY:             return 127;
			case IDS_PICKUP_MSG_DUR:         return 131;
			case IDS_PLAYER_SETUP:           return 224;
			case IDS_OPTION_NAME:             return 392;
			case IDS_OPTION_VALUE:            return 393;
			case IDS_MOVE_CONTROLS:          return 367;
			case IDS_INV_CONTROLS:           return 240;
			case IDS_VIEW_CONTROLS:          return 241;
			case IDS_MISC_CONTROLS:          return 242;
			case IDS_DISPLAY_SUBTITLES:      return 247;
			case IDS_GAME_OPTIONS:           return 392;
			case IDS_GAME_TYPE:              return 388;
			case IDS_PERFORMANCE:            return 273;
			case IDS_SFX:                    return 275;
			case IDS_POLYGRIDBUMP:           return 277;
			case IDS_POLYGRIDFRES:           return 279;
			case IDS_TEXTURE_RES:            return 281;
			case IDS_BILINEAR:               return 285;
			case IDS_SHADOWS:                return 287;
			case IDS_DETAILLEVEL:            return 273;
			case IDS_SOUND_MUSICENABLED:     return 339;
			case IDS_SOUND_MUSICVOL:         return 340;
			case IDS_SOUND_FX:               return 341;
			case IDS_SOUND_FXVOL:            return 342;
			case IDS_SOUND_QUALITY:          return 343;
			case IDS_MUSIC_QUALITY:          return 546;
			case IDS_SOUND_NONE:             return 344;
			case IDS_SOUND_IMA:              return 345;
			case IDS_LOW:                    return 346;
			case IDS_MEDIUM:                 return 347;
			case IDS_HIGH:                   return 348;
			case IDS_CUSTOMIZED:             return 349;
			case IDS_MOUSE_MOUSELOOK:        return 350;
			case IDS_MOUSE_LOOKSPRING:       return 351;
			case IDS_MOUSE_INVERTYAXIS:      return 352;
			case IDS_MOUSE_SENSITIVITY:      return 353;
			case IDS_MOUSE_INPUTRATE:        return 354;
			case IDS_MOUSE_LEFTBUTTON:       return 355;
			case IDS_MOUSE_MIDDLEBUTTON:     return 356;
			case IDS_MOUSE_RIGHTBUTTON:      return 357;
			case IDS_JOYSTICK_USE:           return 358;
			case IDS_JOYSTICK_TURN:          return 359;
			case IDS_JOYSTICK_LOOK:          return 360;
			case IDS_JOYSTICK_MOVE:          return 361;
			case IDS_JOYSTICK_STRAFE:        return 362;
			case IDS_JOYSTICK_BUTTONNUM:     return 363;
			case IDS_JOYSTICK_AXIS:          return 364;
			case IDS_JOYSTICK_ACTION:        return 365;
			case IDS_DISPLAY_BITDEPTH:       return 372;
			case IDS_ANTIALIAS:              return 373;
			case IDS_GAMMA:                  return 125;
			case IDS_VSYNC:                  return 538;
			case IDS_DISPLAY_CURRENTMODE:    return 331;
			case IDS_HARDWARE_CURSOR:        return 588;
			case IDS_SPEECH_FXVOL:           return 467;
			case IDS_DISPLAY_RENDERER:       return 380;
			case IDS_ADVCONTROLS_RUNLOCK:    return 374;
			case IDS_NEW_EASY:               return 375;
			case IDS_NEW_MEDIUM:             return 376;
			case IDS_NEW_HARD:               return 377;
			case IDS_DISPLAY_RESOLUTION:     return 381;
			case 30020:                      return 382; // IDS_TRON_DIFFICULTY
			case IDS_HELP_PROFILE:           return 111;
			case IDS_HELP_SOUNDVOL:          return 181;
			case IDS_HELP_SOUNDQUAL:         return 182;
			case IDS_HELP_SETCONTROL:        return 174;
			case IDS_HELP_CUSTOMCONTROLS:    return 175;
			case IDS_HELP_MOUSE:             return 176;
			case IDS_HELP_JOYSTICK:          return 177;
			case IDS_HELP_ADVCONTROLS:       return 178;
			case IDS_HELP_RESTORE:            return 179;
			case IDS_HELP_SPEECHVOL:         return 468;
			case IDS_HELP_GAME_OPTIONS:      return 246;
			case IDS_HELP_PERFORMANCE:       return 274;
			case IDS_HELP_SFX:               return 276;
			case IDS_HELP_POLYGRIDBUMP:      return 278;
			case IDS_HELP_POLYGRIDFRES:      return 280;
			case IDS_HELP_TEXTURE_RES:       return 282;
			case IDS_HELP_BILINEAR:          return 286;
			case IDS_HELP_DETAILLEVEL:       return 157;
			case IDS_HELP_MUSIC:             return 183;
			case IDS_HELP_MUSICVOL:          return 184;
			case IDS_HELP_MOUSELOOK:         return 193;
			case IDS_HELP_MOUSE_SENSE:       return 194;
			case IDS_HELP_MOUSE_INPUT:       return 195;
			case IDS_HELP_MOUSE_BUTTON:      return 196;
			case IDS_HELP_NORMALTURN:        return 197;
			case IDS_HELP_FASTTURN:          return 198;
			case IDS_HELP_LOOKUP:            return 199;
			case IDS_HELP_HEADBOB:           return 128;
			case IDS_HELP_WEAPONSWAY:        return 129;
			case IDS_HELP_PICKUP_MSG_DUR:    return 130;
			case IDS_HELP_VSYNC:             return 539;
			case IDS_HELP_HARDWARE_CURSOR:   return 589;
			case IDS_HELP_SUBTITLES:         return 255;
			case IDS_HELP_RUNLOCK:           return 160;
			case IDS_HELP_SOUNDFX:           return 180;
			case IDS_HELP_USEJOYSTICK:       return 186;
			case IDS_HELP_INVERTAXIS:        return 187;
			case IDS_HELP_DEADZONE:          return 188;
			case IDS_HELP_ANALOG:            return 189;
			case IDS_HELP_JOY_SENSE:         return 190;
			case IDS_HELP_JOY_CENTER:        return 191;
			case IDS_HELP_INVERTY:           return 192;
			case IDS_HELP_SINGLEPLAYER:      return 140;
			case IDS_HELP_MULTIPLAYER:       return 141;
			case IDS_HELP_OPTIONS:           return 142;
			case IDS_HELP_EXIT:              return 143;
			case IDS_HELP_NEW:               return 144;
			case IDS_HELP_LOAD:              return 145;
			case IDS_HELP_SAVE:              return 146;
			case IDS_HELP_CUSTOM:            return 147;
			case IDS_HELP_PROFILE_CREATE:    return 148;
			case IDS_HELP_BACK:              return 149;
			case IDS_HELP_DIFFICULTY:        return 150;
			case IDS_HELP_DISPLAY:           return 151;
			case IDS_HELP_SOUND:             return 152;
			case IDS_HELP_CONTROLS:          return 153;
			case IDS_HELP_RENDERER:          return 154;
			case IDS_HELP_RESOLUTION:        return 155;
			case IDS_HELP_GAMMA:             return 139;
			case IDS_HELP_CONTINUE_GAME:     return 124;
			default:                         return nGameId;
		}
	}
}

bool IsRussianLanguageEnabled()
{
#ifdef __ANDROID__
	static const bool s_bRussian = []() {
		FILE* pFile = fopen("launcher-language.txt", "rb");
		if (!pFile)
		{
			fprintf(stderr, "LTRUS: launcher-language.txt missing; using English strings\n");
			return false;
		}
		char language[8] = {};
		fgets(language, sizeof(language), pFile);
		fclose(pFile);
		const bool russian = language[0] == 'r' && language[1] == 'u';
		fprintf(stderr, "LTRUS: russian.rez language override=%s\n", russian ? "Russian" : "English");
		return russian;
	}();
	return s_bRussian;
#else
	// CRES.LLD is supplied by russian.rez. Its presence is the language switch for
	// desktop and browser builds too; without that archive, keep the retail English UI.
	static const bool s_bRussian = []() {
		ILTStream* pStream = LTNULL;
		if (g_pLTClient->OpenFile("CRES.LLD", &pStream) != LT_OK || !pStream)
			return false;
		pStream->Release();
		return true;
	}();
	return s_bRussian;
#endif
}

uint32 LoadRussianString(int nId, char* pBuf, uint32 nBufLen)
{
	if (!pBuf || !nBufLen) return 0;
	if (const char* pCustom = RussianCustomText(nId))
	{
		std::string text = Utf8ToCodePage1251(pCustom);
		uint32 nCopy = (uint32)text.size();
		if (nCopy >= nBufLen) nCopy = nBufLen - 1;
		memcpy(pBuf, text.data(), nCopy);
		pBuf[nCopy] = '\0';
		return nCopy;
	}
	const std::unordered_map<int, std::string>& table = GetRussianTable();
	auto it = table.find(RussianResourceId(nId));
	if (it == table.end()) return 0;
	uint32 nLen = (uint32)it->second.size();
	if (nLen >= nBufLen) nLen = nBufLen - 1;
	memcpy(pBuf, it->second.data(), nLen);
	pBuf[nLen] = '\0';
	return nLen;
}

uint32 LoadRetailString(int nId, char* pBuf, uint32 nBufLen)
{
	if (!pBuf || !nBufLen) return 0;
	if (IsRussianLanguageEnabled() && LoadRussianString(nId, pBuf, nBufLen))
		return (uint32)strlen(pBuf);

	const std::unordered_map<int, std::string>& table = GetRetailTable();
	auto it = table.find(nId);
	if (it == table.end()) return 0;

	uint32 nLen = (uint32)it->second.size();
	if (nLen >= nBufLen) nLen = nBufLen - 1;
	memcpy(pBuf, it->second.data(), nLen);
	pBuf[nLen] = '\0';
	return nLen;
}

const char* LoadRetailText(const char* sName)
{
	static std::unordered_map<std::string, std::string> s_Texts;
	auto it = s_Texts.find(sName);
	if (it != s_Texts.end()) return it->second.c_str();

	std::vector<uint8> data;
	if (!ReadRetailFile(data))
	{
		g_pLTClient->CPrint("Cannot open %s. Mount GameDLL.rez to get the retail text %s.", kRetailResourceFile, sName);
		return LTNULL;
	}
	std::string text;
	if (!FindTextResource(data, sName, text))
	{
		g_pLTClient->CPrint("%s has no TEXT resource %s.", kRetailResourceFile, sName);
		return LTNULL;
	}
	return s_Texts.emplace(sName, std::move(text)).first->second.c_str();
}

uint32 FormatRetailString(int nId, char* pBuf, uint32 nBufLen, int nArg1, int nArg2)
{
	if (!pBuf || !nBufLen) return 0;
	char szFormat[256];
	if (!LoadRetailString(nId, szFormat, sizeof(szFormat)))
	{
		pBuf[0] = 0;
		return 0;
	}

	std::string sOut;
	for (const char* p = szFormat; *p; ++p)
	{
		if (p[0] == '%' && p[1] == '%')
		{
			sOut += '%';
			++p;
			continue;
		}
		// An insert is %<n>!<printf format>!. These strings use d only.
		if (p[0] == '%' && (p[1] == '1' || p[1] == '2') && p[2] == '!')
		{
			const char* pEnd = strchr(p + 3, '!');
			if (pEnd)
			{
				sOut += std::to_string(p[1] == '1' ? nArg1 : nArg2);
				p = pEnd;
				continue;
			}
		}
		sOut += *p;
	}
	strncpy(pBuf, sOut.c_str(), nBufLen - 1);
	pBuf[nBufLen - 1] = 0;
	return (uint32)strlen(pBuf);
}

uint32 FormatRetailText(int nId, char* pBuf, uint32 nBufLen, const char* pszArg1)
{
	if (!pBuf || !nBufLen) return 0;
	char szFormat[512];
	if (!LoadRetailString(nId, szFormat, sizeof(szFormat)))
	{
		pBuf[0] = 0;
		return 0;
	}

	std::string sOut;
	for (const char* p = szFormat; *p; ++p)
	{
		if (p[0] == '%' && p[1] == '%')
		{
			sOut += '%';
			++p;
			continue;
		}
		if (!strncmp(p, "%1!s!", 5))
		{
			sOut += pszArg1 ? pszArg1 : "";
			p += 4;
			continue;
		}
		sOut += *p;
	}
	strncpy(pBuf, sOut.c_str(), nBufLen - 1);
	pBuf[nBufLen - 1] = 0;
	return (uint32)strlen(pBuf);
}

std::string RetailString(int nId)
{
	char szText[512];
	if (!LoadRetailString(nId, szText, sizeof(szText)))
	{
		g_pLTClient->CPrint("RetailStrings: retail string %d is missing.", nId);
		return std::string();
	}
	return szText;
}

std::string LocalizedMenuString(int nId)
{
	if (IsRussianLanguageEnabled())
		return RetailString(nId);

	// For an English launch, use the same language resource path as the rest of
	// the game's UI. The retail table is only a fallback for IDs absent there.
	const char* pGameText = LoadTempString(nId);
	if (pGameText && pGameText[0])
		return pGameText;
	return RetailString(nId);
}

void CRetailHelp::Use(uint32 nId)
{
	for (uint32 nUsed : m_Ids)
	{
		if (nUsed == nId)
			return;
	}
	m_Ids.push_back(nId);
}

bool CRetailHelp::Get(uint32 nId, char* pBuf, int nBufLen) const
{
	for (uint32 nUsed : m_Ids)
	{
		if (nUsed == nId)
			return LoadRetailString(nId, pBuf, nBufLen) != 0;
	}
	return false;
}
